// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// window_preferences.c: Preferences and the settings. It lays out the rows of Preferences and takes their input.
// It applies each setting as it changes, and reads the settings that orior's folder saved.
#include "../../cli/src/messages/messages.h"
#include "window_internal.h"

// whether `name` is `key`
int window_is(const GuiWindowCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->key, .cap = CLI_LABEL_MAX_LEN});
}

unsigned int window_words_split(const GuiWindowCtx *args)
{
    VerbaLinea line = {args->value_out, CLI_PATH_MAX_LEN, 0ULL};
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

// The box that asks for the words of the command `name`, opened where the command runs without the words it needs.
// Its label names the words, and its empty field shows an example of them. Each comes from the command's row in the
// catalog: its input and its hint, else its label and its pattern of words. Enter runs the command with the words
// typed, a space between two of them. 1, as the command's run counts as done.
//
// A run that no person chose, as a command through the door, opens no box. The command refuses with a notice of the
// words it needs, and the call gives 0
int window_words_ask(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    CliItem item;
    const int named = cli_menus_named(&(CliMenusCfg){.name = args->name, .item = &item});
    if (!window->words_asking)
    {
        char said[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea line = {said, sizeof(said), 0ULL};
        const char *const wanted =
            (named && (item.input != NULL) && (item.input[0] != '\0')) ? item.input : (named ? item.args : "");
        cli_message_put(&(CliMessageCfg){.id = "window-preferences.needs-arguments",
                                         .out = &line,
                                         .names = (const char *const[]){"command", "arguments"},
                                         .values = (const char *const[]){args->name, wanted},
                                         .count = 2u});
        cli_notice_post(&(CliNoticesCfg){.text = (mmgr_line_finish(&line) != 0ULL) ? said : args->name, .failed = 1});
        return 0;
    }
    VerbaLinea command = {window->words_command, sizeof(window->words_command), 0ULL};
    mmgr_line_put(&command, args->name);
    (void)mmgr_line_finish(&command);
    window->words_given[0] = '\0';
    VerbaLinea keys = {window->words_keys, sizeof(window->words_keys), 0ULL};
    mmgr_line_put(&keys, named ? item.keys : "");
    (void)mmgr_line_finish(&keys);
    const int has_input = named && (item.input != NULL) && (item.input[0] != '\0');
    const int has_hint = named && (item.hint != NULL) && (item.hint[0] != '\0');
    EMBED_CALL(gui_rename.open_empty, GuiRenameCfg, .rename = &window->words, .text = NULL,
               .label = has_input ? item.input : (named ? item.label : NULL),
               .hint = has_hint ? item.hint : (named ? item.args : NULL));
    window->pending = 1;
    return 1;
}

int window_words_rest_ask(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    if (!EMBED_CALL(window_words_ask, GuiWindowCtx, .window = window, .name = args->name))
    {
        return 0;
    }
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = window->words_given, .src = args->words[0], .cap = sizeof(window->words_given)});
    return 1;
}

// the setting `key` saved as `value` in orior's folder, or taken out where `value` is NULL
void window_setting_save(const GuiWindowCtx *args)
{
    char folder[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder) &&
        !cli_state_value_save(
            &(CliStateValueCfg){.folder = folder, .key = args->key, .value = args->value, .err_msg = &err_msg}))
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : cli_message("window-notice.cannot-save-setting"),
            .failed = 1});
    }
}

// a percent saved in orior's folder as the setting `key`
EMBED_INLINE void window_percent_save(const GuiWindowCtx *args)
{
    char text[8];
    VerbaLinea value = {text, sizeof(text), 0ULL};
    mmgr_line_decimal(&value, args->percent, 1u);
    (void)mmgr_line_finish(&value);
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = args->key, .value = text);
}

// The frame laid out again at the zoom and the palette, with the system's scale and the window's size kept. A color or
// a zoom reaches the ground, the frame and the view through it
EMBED_INLINE void window_preferences_layout(const GuiWindowCtx *args)
{
    GuiWindow *window = args->window;
    (void)EMBED_CALL(gui_window_width.resize, GuiWindowWidthCfg, .window = window, .width = window->frame.width,
                     .height = window->frame.height, .system_scale = window->system_scale);
    window->pending = 1;
    if (window->preferences_raster.pixels != NULL)
    {
        EMBED_CALL(gui_window_width.preferences_resize, GuiWindowWidthCfg, .window = window,
                   .width = window->preferences.width, .height = window->preferences.height,
                   .system_scale = window->preferences_system_scale);
    }
}

// The settings the window now draws with: the opacities and less motion, and Preferences owes a frame. Where `on` is
// 1, a zoom or a color changed, and the frame lays out again. That layout moves what a menu is on
void window_settings_layout(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const GuiPreferenceValues *const values = &window->preference_values;
    EMBED_CALL(gui_palette_own_bar_percent.opacity_layout, GuiPaletteOwnBarPercentCfg, .own = &window->palette_own,
               .bar_percent = values->bar_percent, .editor_percent = values->editor_percent);
    EMBED_CALL(window_motion_layout, GuiWindowCtx, .window = window);
    window->preferences_pending = 1;
    if ((window->frame.width != 0u) && args->on)
    {
        window_preferences_layout(args);
    }
    window->pending = 1;
}

// each plugin with a palette listed in Preferences by its id, without one the list holds already
static void window_palette_id_each(const CliPluginIdCfg *args)
{
    GuiPreferences *const preferences = (GuiPreferences *)args->context;
    for (unsigned int at = 0u; at < preferences->palettes; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = preferences->palette_name[at], .other = args->id, .cap = GUI_PREFERENCES_TEXT}))
        {
            return;
        }
    }
    EMBED_CALL(gui_preferences_size.palette_add, GuiPreferencesSizeCfg, .preferences = preferences, .text = args->id);
}

// the palette Preferences shows: the window's, or the window's colors with the chosen plugin's tokens
EMBED_INLINE const GuiPalette *window_preferences_palette(const GuiWindowCtx *args)
{
    return (args->window->preferences.palette_chosen == 0u) ? args->window->palette
                                                            : &args->window->palette_choice_own.colors;
}

// Preferences' window opens where it is not open, and closes where it is open
void window_preferences_toggle(const GuiWindowCtx *args)
{
    args->window->preferences.displayed = !args->window->preferences.displayed;
    args->window->preferences.entering = 0;
    args->window->preferences_pending = 1;
    // Preferences opened lists the palettes anew: the window's, then each language plugin's that carries one
    if (args->window->preferences.displayed)
    {
        EMBED_CALL(gui_preferences_size.palettes_clear, GuiPreferencesSizeCfg,
                   .preferences = &args->window->preferences);
        EMBED_CALL(gui_preferences_size.palette_add, GuiPreferencesSizeCfg, .preferences = &args->window->preferences,
                   .text = cli_message("window-preferences.window-palette"));
        EMBED_CALL(cli_plugins_each_id.palettes_each, CliPluginsEachIdCfg, .each = window_palette_id_each,
                   .context = &args->window->preferences);
        // the rights' answers can change in a dialog while Preferences does not show
        EMBED_CALL(window_preference_rights_read, GuiWindowCtx, .window = args->window);
    }
    // Preferences' window closed sends no leave: its pointer goes off with the window, and the main window's pointer
    // follows the next move
    if (!args->window->preferences.displayed)
    {
        GuiPointer *const pointer = &args->window->preferences_pointer;
        (void)EMBED_CALL(gui_pointer_place_table.place, GuiPointerPlaceCfg, .pointer = pointer, .x = pointer->x,
                         .y = pointer->y, .shape = pointer->shape, .shown = 0);
    }
    // Preferences' own lattice runs while its window shows, and its clock stays still while the window does not show
    EMBED_CALL(gui_background.pause, GuiBackgroundCfg, .background_fill = &args->window->preferences_ground,
               .paused = !args->window->preferences.displayed || args->window->lattice_frozen,
               .now_ms = cli_clock_milliseconds());
}

// the percent the text `value` writes into `percent_out`, digits alone, at most three, where it does
EMBED_INLINE void window_percent_read(const GuiWindowCtx *args)
{
    if (args->value == NULL)
    {
        return;
    }
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = 8ULL});
    unsigned long long end = 0ULL;
    const unsigned long long number = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = args->value,
                                                 .at = 0ULL, .size = size, .end = &end);
    if ((size != 0ULL) && (size <= 3ULL) && (end == size))
    {
        // no more than three digits, far inside what an unsigned int represents
        *args->percent_out = (unsigned int)number;
    }
}

// a percent written into the text `value_out`, a row's value, as a row of Settings says it
EMBED_INLINE void window_percent_text(const GuiWindowCtx *args)
{
    VerbaLinea line = {args->value_out, sizeof(((GuiPreferenceRow *)0)->value), 0ULL};
    mmgr_line_decimal(&line, args->percent, 1u);
    mmgr_line_ch(&line, '%');
    (void)mmgr_line_finish(&line);
}

// The section of Preferences that shows the rows under the catalog's chain `name`. The fonts node's rows go in Fonts,
// and the patterns and search nodes' in Files. The sync node's go in Settings Sync, and every other row in Settings
EMBED_INLINE unsigned int window_preference_section(const GuiWindowCtx *args)
{
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "fonts"))
    {
        return GUI_PREFERENCES_FONTS;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "patterns") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "search"))
    {
        return GUI_PREFERENCES_FILES;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "sync"))
    {
        return GUI_PREFERENCES_SYNC;
    }
    return GUI_PREFERENCES_SETTINGS;
}

// The section of Preferences for the button of the catalog's command `name`, at the top of the Preferences menu. A
// theme's commands go in Theme, and the settings files' in Modified. GUI_PREFERENCES_SECTIONS where it has no button
EMBED_INLINE unsigned int window_preference_button_section(const GuiWindowCtx *args)
{
    if (cellul.starts(&(CatenaFinitaCfg){.src = args->name, .other = "theme-", .cap = CLI_LABEL_MAX_LEN}))
    {
        return GUI_PREFERENCES_THEME;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "open-user-settings-json") ||
        EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "open-workspace-settings-json"))
    {
        return GUI_PREFERENCES_MODIFIED;
    }
    return GUI_PREFERENCES_SECTIONS;
}

// A row added at the end of the rows: its section, type, label, key and value, and its note. The note holds the word a
// button's command runs with, or where a line's value comes from. 1, or 0 where the rows are full
EMBED_INLINE int window_preference_line_add(const GuiWindowCtx *args)
{
    GuiPreferenceValues *const values = &args->window->preference_values;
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
EMBED_INLINE void window_preference_keys_under(const GuiWindowCtx *args)
{
    CliItem items[GUI_WINDOW_PREFERENCE_ITEMS];
    const unsigned int count =
        cli_menu_rows(&(CliMenusCfg){.list = args->at, .items = items, .capacity = GUI_WINDOW_PREFERENCE_ITEMS});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CliItem *const item = &items[at];
        if ((item->command == NULL) || item->hidden || item->line || item->setting)
        {
            continue;
        }
        if (item->list != 0u)
        {
            // a node's commands take their names through the node, as File: New File…
            EMBED_CALL(window_preference_keys_under, GuiWindowCtx, .window = args->window, .at = item->list,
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
        mmgr_line_put(&key_line, GUI_WINDOW_KEYS_KEY);
        mmgr_line_put(&key_line, item->command);
        (void)mmgr_line_finish(&key_line);
        (void)EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = args->window,
                         .section = GUI_PREFERENCES_SHORTCUTS, .at = GUI_PREFERENCE_TYPE_KEY, .name = label, .key = key,
                         .value = (item->keys != NULL) ? item->keys : "");
    }
}

// The rows of Keys: every menu's commands, each menu's in turn
EMBED_INLINE void window_preference_keys_add(const GuiWindowCtx *args)
{
    for (unsigned int menu = 0u; menu < cli_menus(); menu += 1u)
    {
        EMBED_CALL(window_preference_keys_under, GuiWindowCtx, .window = args->window,
                   .at = cli_menu_list(&(CliMenusCfg){.menu = menu}),
                   .name = cli_menu_title_text(&(CliMenusCfg){.menu = menu}));
    }
}

// The rows of Notices: a button for each type of notice the reader put away, which shows the type again. A line says
// so where no type is away
EMBED_INLINE void window_preference_notices_add(const GuiWindowCtx *args)
{
    char *const away = cli_notices_away_alloc();
    const unsigned long long size =
        (away != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = away, .cap = CLI_POOL_BYTES}) : 0ULL;
    int added = 0;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                  .text = away, .at = at, .size = size, .set = "\n");
        if (end > at)
        {
            char type[GUI_PREFERENCES_TEXT];
            VerbaLinea type_line = {type, sizeof(type), 0ULL};
            mmgr_line_put_n(&type_line, away + at, end - at);
            (void)mmgr_line_finish(&type_line);
            added = EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = args->window,
                               .section = GUI_PREFERENCES_NOTIFICATIONS, .at = GUI_PREFERENCE_TYPE_ACTION, .name = type,
                               .key = "notice-show-again", .value = cli_message("window-preferences.show-again"),
                               .value_out = type) ||
                    added;
        }
        at = end + 1ULL;
    }
    cli_notices_away_end(&(CliNoticesCfg){.away = away});
    if (!added)
    {
        (void)EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = args->window,
                         .section = GUI_PREFERENCES_NOTIFICATIONS, .at = GUI_PREFERENCE_TYPE_LINE,
                         .name = cli_message("window-preferences.no-notice-put-away"), .key = "", .value = "");
    }
}

// The answers of a right in the order that its row steps through them, and the message that says each one
static const unsigned int s_window_rights_answers[3] = {CLI_SCRIPTS_UNASKED, CLI_SCRIPTS_ALLOWED, CLI_SCRIPTS_REFUSED};
static const char *const s_window_rights_said[3] = {"window-preferences.ask-at-first-use", "window-runs.allow",
                                                    "window-runs.do-not-allow"};
#define GUI_WINDOW_RIGHTS_KEY "rights."
// the most choices that a choice row's note holds
#define GUI_WINDOW_CHOICES 16u
_Static_assert(GUI_PREFERENCES_PLUGINS + 1u == GUI_PREFERENCES_SECTIONS,
               "window_preference_rights_read reads Plugins' rows again as the last rows");

// each plugin that declares a right listed in Plugins by its id, without one the list holds already
static void window_plugin_rights_each(const CliPluginIdCfg *args)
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
// key is GUI_WINDOW_RIGHTS_KEY, the plugin's id, a `.` and the right's name. Its value says the reader's answer, and
// its note holds the answers that it steps through. A key past its bound has no row
EMBED_INLINE void window_preference_rights_add(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferences *const preferences = &window->preferences;
    const GuiPreferenceValues *const values = &window->preference_values;
    char choices[GUI_PREFERENCES_TEXT * 2u];
    VerbaLinea chosen = {choices, sizeof(choices), 0ULL};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        mmgr_line_put(&chosen, cli_message(s_window_rights_said[at]));
        mmgr_line_ch(&chosen, '|');
    }
    (void)mmgr_line_finish(&chosen);
    EMBED_CALL(gui_preferences_size.plugins_clear, GuiPreferencesSizeCfg, .preferences = preferences);
    EMBED_CALL(cli_scripts_rights_each.plugins_each, CliPluginsEachIdCfg, .each = window_plugin_rights_each,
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
            mmgr_line_put(&keyed, GUI_WINDOW_RIGHTS_KEY);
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
            while ((said + 1u < 3u) && (s_window_rights_answers[said] != answer))
            {
                said += 1u;
            }
            (void)EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = window,
                             .section = GUI_PREFERENCES_PLUGINS, .at = GUI_PREFERENCE_TYPE_CHOICE, .name = name,
                             .key = key, .value = cli_message(s_window_rights_said[said]), .value_out = choices);
        }
        preferences->plugin_rows[plugin] = values->rows - first - preferences->plugin_first[plugin];
    }
}

// The rows of Plugins read again in place, as an answer changes outside Preferences. Plugins is the last section. Its
// rows are thus the last rows
void window_preference_rights_read(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferences *const preferences = &window->preferences;
    GuiPreferenceValues *const values = &window->preference_values;
    values->rows = preferences->section_first[GUI_PREFERENCES_PLUGINS];
    EMBED_CALL(window_preference_rights_add, GuiWindowCtx, .window = window);
    preferences->section_rows[GUI_PREFERENCES_PLUGINS] =
        values->rows - preferences->section_first[GUI_PREFERENCES_PLUGINS];
    for (unsigned int row = preferences->section_first[GUI_PREFERENCES_PLUGINS]; row < values->rows; row += 1u)
    {
        preferences->type[row] = values->row[row].type;
    }
    EMBED_CALL(gui_preferences_size.shown, GuiPreferencesSizeCfg, .preferences = preferences);
    preferences->marked = (preferences->marked < preferences->rows) ? preferences->marked : 0u;
    window->preferences_pending = 1;
}

// The lines of Modified: each setting a settings file sets, and its value in force. Then the file and the part of it
// the value comes from. The window reads the reader's own settings files and the tree's. A line says so where none
// sets one
EMBED_INLINE void window_preference_force_add(const GuiWindowCtx *args)
{
    typedef struct
    {
        CliChain reader;
        CliChain tree;
        CliLayers layers;
    } WindowForceRead;
    WindowForceRead *const read = g_platform_guard->temporary_buf_alloc(sizeof(*read), g_cli_settings_owner);
    if (read == NULL)
    {
        return;
    }
    const char *const root = (cli_command_line_root() != NULL) ? cli_command_line_root() : "";
    EMBED_CALL(cli_settings_path_table.reader, CliSettingsPathCfg, .chain = &read->reader);
    EMBED_CALL(cli_settings_path_table.tree, CliSettingsPathCfg, .root = root, .chain = &read->tree);
    EMBED_CALL(cli_settings_root.layers, CliSettingsRootCfg, .reader = &read->reader, .tree = &read->tree, .root = root,
               .layers = &read->layers);
    const CliLayers *const layers = &read->layers;
    int added = 0;
    for (unsigned int at = 0u; (layers->text != NULL) && (at < layers->froms); at += 1u)
    {
        const CliLayerSource *const source = &layers->from[at];
        // the first part of a key's parts is the part in force; the parts under it repeat its key
        if ((at != 0u) && cellul.eq(&(CatenaFinitaCfg){.src = layers->text + layers->from[at - 1u].key,
                                                       .other = layers->text + source->key,
                                                       .cap = CLI_POOL_BYTES}))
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
        added = EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = args->window,
                           .section = GUI_PREFERENCES_MODIFIED, .at = GUI_PREFERENCE_TYPE_LINE,
                           .name = layers->text + source->key, .key = layers->text + source->key,
                           .value = layers->text + source->text, .value_out = from) ||
                added;
    }
    if (!added)
    {
        (void)EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = args->window,
                         .section = GUI_PREFERENCES_MODIFIED, .at = GUI_PREFERENCE_TYPE_LINE,
                         .name = cli_message("window-preferences.no-settings-file-sets"), .key = "", .value = "");
    }
    if (read->layers.text != NULL)
    {
        platform_text_ended(&read->layers.grown);
    }
    const CliChain *const chains[2] = {&read->reader, &read->tree};
    for (unsigned int chain = 0u; chain < 2u; chain += 1u)
    {
        if (chains[chain]->json.node != NULL)
        {
            g_platform_guard->buf_release(chains[chain]->json.node,
                                          mmgr_owner_of_buf(platform_pool_series(), chains[chain]->json.node));
        }
    }
    g_platform_guard->buf_release(read, g_cli_settings_owner);
}

// One row of the section `section` for the catalog's setting `item`, where the chain `name` puts the item in that
// section. Its key is the chain and the item's command, and its value comes from `entries`. The item's arguments give
// its type: the zoom's own key the zoom, `<percent>` a percent, `[on|off]` a switch, `<count>` a count, and any other
// text. The zoom and the two opacities the window draws with read their values from what the window is at. An
// opacity with no value is 100%, and a switch with no value is off
EMBED_INLINE void window_preference_row_add(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    if ((values->rows >= GUI_PREFERENCE_ROWS_MAX) ||
        (EMBED_CALL(window_preference_section, GuiWindowCtx, .name = args->name) != args->section))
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
    const char *const saved = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = args->entries, .key = row->key, .out = saved_text, .capacity = sizeof(saved_text)});
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = GUI_WINDOW_ZOOM_KEY))
    {
        row->type = GUI_PREFERENCE_TYPE_ZOOM;
        EMBED_CALL(window_percent_text, GuiWindowCtx, .value_out = row->value,
                   .percent = EMBED_CALL(gui_preferences_step.preference_zoom_percent, GuiPreferencesStepCfg,
                                         .step = values->zoom_step));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = takes, .key = "<percent>"))
    {
        row->type = GUI_PREFERENCE_TYPE_PERCENT;
        const int bar = EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = GUI_WINDOW_BAR_KEY);
        const int editor = EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = GUI_WINDOW_EDITOR_KEY);
        // an opacity that nothing sets is whole
        unsigned int percent = GUI_PREFERENCE_OPACITY_MAX;
        EMBED_CALL(window_percent_read, GuiWindowCtx, .value = saved, .percent_out = &percent);
        if (bar || editor)
        {
            percent = bar ? values->bar_percent : values->editor_percent;
        }
        EMBED_CALL(window_percent_text, GuiWindowCtx, .value_out = row->value, .percent = percent);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = takes, .key = "[on|off]"))
    {
        // a switch the CLI saves as true or false; one that nothing sets is off
        row->type = GUI_PREFERENCE_TYPE_SWITCH;
        const int on = (saved != NULL) && EMBED_CALL(window_is, GuiWindowCtx, .name = saved, .key = "true");
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_put(&value, on ? "on" : "off");
        (void)mmgr_line_finish(&value);
    }
    else
    {
        row->type = EMBED_CALL(window_is, GuiWindowCtx, .name = takes, .key = "<count>") ? GUI_PREFERENCE_TYPE_COUNT
                                                                                         : GUI_PREFERENCE_TYPE_TEXT;
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_put(&value, (saved != NULL) ? saved : "");
        (void)mmgr_line_finish(&value);
    }
    values->rows += 1u;
}

// The rows of the section `section` under the catalog's list `at`, the chain `name` before their keys. Each setting
// is a row, each command a button, and each node's rows come after it under its own chain. A setting of `each` key,
// as the keys of each command, has a section of its own and no row here. A command at the top of the menu is a button
// where its section is one. A command in a node is a button of the node's section
EMBED_INLINE void window_preference_rows_under(const GuiWindowCtx *args)
{
    CliItem items[GUI_WINDOW_PREFERENCE_ITEMS];
    const unsigned int count =
        cli_menu_rows(&(CliMenusCfg){.list = args->at, .items = items, .capacity = GUI_WINDOW_PREFERENCE_ITEMS});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CliItem *const item = &items[at];
        if ((item->command == NULL) || item->hidden || item->each)
        {
            continue;
        }
        const unsigned int button_section =
            (args->name[0] == '\0') ? EMBED_CALL(window_preference_button_section, GuiWindowCtx, .name = item->command)
                                    : EMBED_CALL(window_preference_section, GuiWindowCtx, .name = args->name);
        const char *const label = (item->label != NULL) ? item->label : item->command;
        if (item->setting)
        {
            EMBED_CALL(window_preference_row_add, GuiWindowCtx, .window = args->window, .item = item,
                       .name = args->name, .entries = args->entries, .section = args->section);
        }
        else if ((item->list == 0u) && !item->line && (button_section == args->section))
        {
            (void)EMBED_CALL(window_preference_line_add, GuiWindowCtx, .window = args->window, .section = args->section,
                             .at = GUI_PREFERENCE_TYPE_ACTION, .name = label, .key = item->command, .value = label);
        }
        else if ((item->list != 0u) && (args->name[0] == '\0'))
        {
            // a node of the menu, one level down: its chain is its own command
            EMBED_CALL(window_preference_rows_under, GuiWindowCtx, .window = args->window, .at = item->list,
                       .name = item->command, .entries = args->entries, .section = args->section);
        }
    }
}

// Less motion, the window's own switch, added as a row of Settings
EMBED_INLINE void window_preference_reduce_add(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    if (values->rows < GUI_PREFERENCE_ROWS_MAX)
    {
        GuiPreferenceRow *const row = &values->row[values->rows];
        memor.set(&(MemoriaCfg){.dst = row, .val = 0, .bytes = sizeof(*row)});
        VerbaLinea label = {row->label, sizeof(row->label), 0ULL};
        mmgr_line_put(&label, cli_message("window-preferences.reduce-motion"));
        (void)mmgr_line_finish(&label);
        VerbaLinea key = {row->key, sizeof(row->key), 0ULL};
        mmgr_line_put(&key, GUI_WINDOW_REDUCE_KEY);
        (void)mmgr_line_finish(&key);
        row->type = GUI_PREFERENCE_TYPE_SWITCH;
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_put(&value, window->motion_saved ? "on" : "off");
        (void)mmgr_line_finish(&value);
        values->rows += 1u;
    }
}

// Every section's rows read again from the catalog's Preferences menu and the settings in `entries`, one section after
// another so that each section's rows are together. Less motion, the window's own switch, ends Settings. Colors has
// no rows. Plugins' rows come from the plugins' rights
void window_preference_rows_read(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    GuiPreferences *const preferences = &window->preferences;
    values->rows = 0u;
    // the settings' menu, found by its word and not by its title, which the reader's language changes
    unsigned int settings_menu = 0u;
    const int settings_listed =
        cli_menu_by_name(&(CliCommandsWordCfg){.word_text = CLI_SETTINGS_MENU, .menu_pointer = &settings_menu});
    for (unsigned int section = 0u; section < GUI_PREFERENCES_SECTIONS; section += 1u)
    {
        preferences->section_first[section] = values->rows;
        if ((section != GUI_PREFERENCES_COLORS) && settings_listed)
        {
            EMBED_CALL(window_preference_rows_under, GuiWindowCtx, .window = window,
                       .at = cli_menu_list(&(CliMenusCfg){.menu = settings_menu}), .name = "", .entries = args->entries,
                       .section = section);
        }
        if (section == GUI_PREFERENCES_SETTINGS)
        {
            EMBED_CALL(window_preference_reduce_add, GuiWindowCtx, .window = window);
        }
        else if (section == GUI_PREFERENCES_SHORTCUTS)
        {
            EMBED_CALL(window_preference_keys_add, GuiWindowCtx, .window = window);
        }
        else if (section == GUI_PREFERENCES_MODIFIED)
        {
            EMBED_CALL(window_preference_force_add, GuiWindowCtx, .window = window);
        }
        else if (section == GUI_PREFERENCES_NOTIFICATIONS)
        {
            EMBED_CALL(window_preference_notices_add, GuiWindowCtx, .window = window);
        }
        else if (section == GUI_PREFERENCES_PLUGINS)
        {
            EMBED_CALL(window_preference_rights_add, GuiWindowCtx, .window = window);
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

// the zoom row `at` set to the step `step`: the step saved, the row's value said, and the window arranged again where
// the zoom moved
EMBED_INLINE void window_preference_zoom_set(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    GuiPreferenceRow *const row = &values->row[args->at];
    const int zoomed = args->step != values->zoom_step;
    values->zoom_step = args->step;
    const unsigned int percent =
        EMBED_CALL(gui_preferences_step.preference_zoom_percent, GuiPreferencesStepCfg, .step = args->step);
    EMBED_CALL(window_percent_save, GuiWindowCtx, .key = GUI_WINDOW_ZOOM_KEY, .percent = percent);
    EMBED_CALL(window_percent_text, GuiWindowCtx, .value_out = row->value, .percent = percent);
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = zoomed);
}

// The zoom moved a step in, a step out, or back to its default, as the command `name` asks: zoom-in, zoom-out or
// zoom-reset. The steps stop at their ends. Preferences' zoom row shows the new zoom where Preferences has the row
void window_zoom_stepped(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    unsigned int step = GUI_PREFERENCE_ZOOM_DEFAULT_STEP;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "zoom-in"))
    {
        step = (values->zoom_step + 1u < GUI_PREFERENCE_ZOOM_STEPS) ? (values->zoom_step + 1u) : values->zoom_step;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->name, .key = "zoom-out"))
    {
        step = (values->zoom_step > 0u) ? (values->zoom_step - 1u) : 0u;
    }
    for (unsigned int at = 0u; at < values->rows; at += 1u)
    {
        if (values->row[at].type == GUI_PREFERENCE_TYPE_ZOOM)
        {
            EMBED_CALL(window_preference_zoom_set, GuiWindowCtx, .window = window, .at = at, .step = step);
            return;
        }
    }
    const int zoomed = step != values->zoom_step;
    values->zoom_step = step;
    EMBED_CALL(window_percent_save, GuiWindowCtx, .key = GUI_WINDOW_ZOOM_KEY,
               .percent =
                   EMBED_CALL(gui_preferences_step.preference_zoom_percent, GuiPreferencesStepCfg, .step = step));
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = zoomed);
}

// The percent row `at` set to `percent`: the percent saved and the row's value said. The bar's and the editor's
// opacity also move what the window draws
EMBED_INLINE void window_preference_percent_set(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    GuiPreferenceRow *const row = &values->row[args->at];
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = GUI_WINDOW_BAR_KEY))
    {
        values->bar_percent = args->percent;
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = GUI_WINDOW_EDITOR_KEY))
    {
        values->editor_percent = args->percent;
    }
    EMBED_CALL(window_percent_save, GuiWindowCtx, .key = row->key, .percent = args->percent);
    EMBED_CALL(window_percent_text, GuiWindowCtx, .value_out = row->value, .percent = args->percent);
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 0);
}

// A slider dragged: the zoom's or the percent's value at the share of its track the pointer is at, in thousandths.
// The value goes to the nearest step of the zoom, and to the nearest whole percent
EMBED_INLINE void window_preference_slid(const GuiWindowCtx *args)
{
    const GuiPreferenceValues *const values = &args->window->preference_values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    const GuiPreferenceRow *const row = &values->row[args->change->at];
    const unsigned int share = (args->change->share > 1000u) ? 1000u : args->change->share;
    if (row->type == GUI_PREFERENCE_TYPE_ZOOM)
    {
        const unsigned int step = ((share * (GUI_PREFERENCE_ZOOM_STEPS - 1u)) + 500u) / 1000u;
        if (step != values->zoom_step)
        {
            EMBED_CALL(window_preference_zoom_set, GuiWindowCtx, .window = args->window, .at = args->change->at,
                       .step = step);
        }
    }
    else if (row->type == GUI_PREFERENCE_TYPE_PERCENT)
    {
        const unsigned int percent = ((share * GUI_PREFERENCE_OPACITY_MAX) + 500u) / 1000u;
        unsigned int located = 0u;
        EMBED_CALL(window_percent_read, GuiWindowCtx, .value = row->value, .percent_out = &located);
        if (percent != located)
        {
            EMBED_CALL(window_preference_percent_set, GuiWindowCtx, .window = args->window, .at = args->change->at,
                       .percent = percent);
        }
    }
}

// The answer `at` among the choices of the row of a right `row`, put into the plugin's store. The id is between
// GUI_WINDOW_RIGHTS_KEY and the key's last `.`, and the right's name follows it. 1, or 0 with a notice of why
EMBED_INLINE int window_preference_right_set(const GuiWindowCtx *args)
{
    const char *const key = args->window->preference_values.row[args->row].key;
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = GUI_PREFERENCES_TEXT});
    const char *const dot = cellul.chr_last(&(CatenaFinitaCfg){.src = key, .cap = size, .byte = '.'});
    const unsigned long long from = sizeof(GUI_WINDOW_RIGHTS_KEY) - 1u;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // the id ends at the key's last dot, after one byte of it at the least
    const unsigned long long end = (dot != NULL) ? (unsigned long long)(dot - key) : 0ULL;
    char id[GUI_PREFERENCES_TEXT];
    VerbaLinea plugin = {id, sizeof(id), 0ULL};
    mmgr_line_put_n(&plugin, key + from, (end > from) ? (end - from) : 0ULL);
    (void)mmgr_line_finish(&plugin);
    unsigned int right = 0u;
    while ((right < CLI_SCRIPTS_RIGHTS) && (end > from) &&
           !cellul.eq(&(CatenaFinitaCfg){
               .src = key + end + 1u,
               .other = EMBED_CALL(cli_scripts_rights.right_name, CliScriptsRightsCfg, .id = id, .right = right),
               .cap = GUI_PREFERENCES_TEXT}))
    {
        right += 1u;
    }
    const int set = EMBED_CALL(cli_scripts_rights.answer_set, CliScriptsRightsCfg, .id = id,
                               .right = (end > from) ? right : CLI_SCRIPTS_RIGHTS,
                               .answer = s_window_rights_answers[args->at], .err_msg = &err_msg);
    if (!set)
    {
        cli_notice_post(&(CliNoticesCfg){
            .text = (mmgr_line_finish(&err_msg) != 0ULL) ? why : cli_message("window-notice.cannot-save-setting"),
            .failed = 1});
    }
    return set;
}

// The choice row `at` moved `by` among the choices that its note holds, round past an end where `round` is on. A row of
// a right puts its answer into the plugin's store, and its value stays where the store refuses it. The window saves any
// other choice in orior's folder
EMBED_INLINE void window_preference_choice_step(const GuiWindowCtx *args)
{
    GuiPreferenceRow *const row = &args->window->preference_values.row[args->change->at];
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = row->note, .cap = sizeof(row->note)});
    unsigned long long start[GUI_WINDOW_CHOICES];
    unsigned long long length[GUI_WINDOW_CHOICES];
    unsigned int count = 0u;
    unsigned int located = 0u;
    unsigned long long at = 0ULL;
    while ((at < size) && (count < GUI_WINDOW_CHOICES))
    {
        const char *const bar = cellul.chr(&(CatenaFinitaCfg){.src = row->note + at, .cap = size - at, .byte = '|'});
        const unsigned long long stop = (bar != NULL) ? (unsigned long long)(bar - row->note) : size;
        char choice[GUI_PREFERENCES_TEXT];
        VerbaLinea said = {choice, sizeof(choice), 0ULL};
        mmgr_line_put_n(&said, row->note + at, stop - at);
        (void)mmgr_line_finish(&said);
        located = cellul.eq(&(CatenaFinitaCfg){.src = choice, .other = row->value, .cap = GUI_PREFERENCES_TEXT})
                      ? count
                      : located;
        start[count] = at;
        length[count] = stop - at;
        count += 1u;
        at = stop + 1ULL;
    }
    if (count == 0u)
    {
        return;
    }
    // a count of choices is far inside what an int represents
    const int moved = (int)located + args->change->by;
    const int last = (int)count - 1;
    const int wrapped = (moved < 0) ? last : ((moved > last) ? 0 : moved);
    const int clamped = (moved < 0) ? 0 : ((moved > last) ? last : moved);
    // the place is not negative past the tests above
    const unsigned int chosen = (unsigned int)(args->change->round ? wrapped : clamped);
    if (cellul.starts(
            &(CatenaFinitaCfg){.src = row->key, .other = GUI_WINDOW_RIGHTS_KEY, .cap = GUI_PREFERENCES_TEXT}) &&
        ((chosen >= 3u) || !EMBED_CALL(window_preference_right_set, GuiWindowCtx, .window = args->window,
                                       .row = args->change->at, .at = chosen)))
    {
        return;
    }
    VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
    mmgr_line_put_n(&value, row->note + start[chosen], length[chosen]);
    (void)mmgr_line_finish(&value);
    if (!cellul.starts(
            &(CatenaFinitaCfg){.src = row->key, .other = GUI_WINDOW_RIGHTS_KEY, .cap = GUI_PREFERENCES_TEXT}))
    {
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = row->key, .value = row->value);
    }
}

// a row of Settings moved: the window takes what the row is at and saves it in orior's folder, by the row's type
EMBED_INLINE void window_preference_step(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    GuiPreferenceRow *const row = &values->row[args->change->at];
    if (row->type == GUI_PREFERENCE_TYPE_ZOOM)
    {
        EMBED_CALL(window_preference_zoom_set, GuiWindowCtx, .window = window, .at = args->change->at,
                   .step = EMBED_CALL(gui_preferences_step.preference_zoom_move, GuiPreferencesStepCfg,
                                      .step = values->zoom_step, .by = args->change->by, .round = args->change->round));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = GUI_WINDOW_REDUCE_KEY))
    {
        // chosen, it asks for the opposite of what the window now does
        window->motion_saved = !window->motion_still;
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = GUI_WINDOW_REDUCE_KEY,
                   .value = window->motion_saved ? "true" : "false");
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_put(&value, window->motion_saved ? "on" : "off");
        (void)mmgr_line_finish(&value);
        EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 0);
    }
    else if (row->type == GUI_PREFERENCE_TYPE_SWITCH)
    {
        // A switch turned over, and saved as the CLI saves it. Where the window reads its key, it goes into what the
        // window draws with
        const int on = !EMBED_CALL(window_is, GuiWindowCtx, .name = row->value, .key = "on");
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = row->key, .value = on ? "true" : "false");
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_put(&value, on ? "on" : "off");
        (void)mmgr_line_finish(&value);
        EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = row->key,
                   .value = on ? "true" : "false");
    }
    else if (row->type == GUI_PREFERENCE_TYPE_PERCENT)
    {
        unsigned int located = 0u;
        EMBED_CALL(window_percent_read, GuiWindowCtx, .value = row->value, .percent_out = &located);
        EMBED_CALL(window_preference_percent_set, GuiWindowCtx, .window = window, .at = args->change->at,
                   .percent = EMBED_CALL(gui_preferences_percent.preference_opacity_move, GuiPreferencesPercentCfg,
                                         .percent = located, .by = args->change->by, .round = args->change->round));
    }
    else if (row->type == GUI_PREFERENCE_TYPE_COUNT)
    {
        // a count moved one at a time, never below 0
        unsigned long long end = 0ULL;
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = row->value, .cap = sizeof(row->value)});
        unsigned long long count = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = row->value, .at = 0ULL,
                                              .size = size, .end = &end);
        count = (args->change->by < 0) ? ((count == 0ULL) ? 0ULL : count - 1ULL) : count + 1ULL;
        VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
        mmgr_line_decimal(&value, count, 1u);
        (void)mmgr_line_finish(&value);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = row->key, .value = row->value);
    }
    else if (row->type == GUI_PREFERENCE_TYPE_CHOICE)
    {
        EMBED_CALL(window_preference_choice_step, GuiWindowCtx, .window = window, .change = args->change);
    }
    else if (row->type == GUI_PREFERENCE_TYPE_TEXT)
    {
        // a row of text takes typed keys in place, from the value it holds
        GuiPreferences *const preferences = &window->preferences;
        const unsigned long long size =
            cellul.len(&(CatenaFinitaCfg){.src = row->value, .cap = sizeof(preferences->entered) - 1u});
        memor.cpy(&(MemoriaCfg){.dst = preferences->entered, .src = row->value, .bytes = size});
        // a value's bytes are fewer than its field holds, far inside what an unsigned int counts
        preferences->entered_length = (unsigned int)size;
        preferences->entering = 1;
    }
}

// the text typed for the row `at` taken as its value and saved in orior's folder
EMBED_INLINE void window_preference_typed(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    GuiPreferenceRow *const row = &values->row[args->change->at];
    VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
    mmgr_line_put_n(&value, window->preferences.entered, window->preferences.entered_length);
    (void)mmgr_line_finish(&value);
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = row->key, .value = row->value);
}

// The row `at` taken out of the rows, and the rows after it moved up a place. The section that had it holds one row
// fewer, and each section after it starts a row sooner
EMBED_INLINE void window_preference_row_remove(const GuiWindowCtx *args)
{
    GuiPreferenceValues *const values = &args->window->preference_values;
    GuiPreferences *const preferences = &args->window->preferences;
    if (args->at >= values->rows)
    {
        return;
    }
    const unsigned int section = values->row[args->at].section;
    for (unsigned int row = args->at; row + 1u < values->rows; row += 1u)
    {
        values->row[row] = values->row[row + 1u];
        preferences->type[row] = preferences->type[row + 1u];
    }
    values->rows -= 1u;
    preferences->section_rows[section] -= (preferences->section_rows[section] != 0u) ? 1u : 0u;
    for (unsigned int after = section + 1u; after < GUI_PREFERENCES_SECTIONS; after += 1u)
    {
        preferences->section_first[after] -= (preferences->section_first[after] != 0u) ? 1u : 0u;
    }
    preferences->first = preferences->section_first[preferences->section];
    preferences->rows = preferences->section_rows[preferences->section];
    const unsigned int last_row = (preferences->rows != 0u) ? preferences->rows - 1u : 0u;
    preferences->marked = (preferences->marked < preferences->rows) ? preferences->marked : last_row;
}

// A button pressed: its row's command run, with the row's note as its word where the note holds one. A type of notice
// displayed again leaves Notices
EMBED_INLINE void window_preference_acted(const GuiWindowCtx *args)
{
    const GuiPreferenceValues *const values = &args->window->preference_values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    const GuiPreferenceRow *const row = &values->row[args->change->at];
    const char *const words[1] = {row->note};
    const unsigned int count = (row->note[0] != '\0') ? 1u : 0u;
    if (!EMBED_CALL(window_command_run, GuiWindowCtx, .window = args->window, .name = row->key, .words = words,
                    .count = count))
    {
        char said[GUI_PREFERENCES_TEXT * 2u];
        VerbaLinea line = {said, sizeof(said), 0ULL};
        cli_message_put(&(CliMessageCfg){.id = "window-preferences.window-no-part-yet",
                                         .out = &line,
                                         .names = (const char *const[]){"label"},
                                         .values = (const char *const[]){row->label},
                                         .count = 1u});
        (void)mmgr_line_finish(&line);
        cli_notice_post(&(CliNoticesCfg){.text = said, .failed = 1});
        return;
    }
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = row->key, .key = "notice-show-again"))
    {
        EMBED_CALL(window_preference_row_remove, GuiWindowCtx, .window = args->window, .at = args->change->at);
    }
}

// A row's keys set, as `keyed` is 1, to the keys pressed, or taken off as it is 0. The row's key is `keys.` and the
// command. The settings keep the keys under it, and they go over the command's keys at once
EMBED_INLINE void window_preference_keyed(const GuiWindowCtx *args)
{
    GuiPreferenceValues *const values = &args->window->preference_values;
    if (args->change->at >= values->rows)
    {
        return;
    }
    GuiPreferenceRow *const row = &values->row[args->change->at];
    VerbaLinea value = {row->value, sizeof(row->value), 0ULL};
    if (args->on)
    {
        mmgr_line_put_n(&value, args->window->preferences.entered, args->window->preferences.entered_length);
    }
    (void)mmgr_line_finish(&value);
    EMBED_CALL(window_setting_save, GuiWindowCtx, .key = row->key, .value = row->value);
    cli_commands_keys_own(&(CliMenusCfg){.command = row->key + sizeof(GUI_WINDOW_KEYS_KEY) - 1u, .keys = row->value});
}

// The palette `at` of Preferences' list chosen. The window's palette shows its own colors from the first. A plugin's
// palette shows the window's colors with that plugin's tokens, from the first token
void window_palette_choose(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferences *const preferences = &window->preferences;
    if (args->change->at == 0u)
    {
        preferences->color_first = 0u;
        return;
    }
    GuiPaletteOwn *const choice = &window->palette_choice_own;
    choice->colors = window->palette_own.colors;
    choice->colors.token = choice->token;
    EMBED_CALL(gui_palette_own.tokens_clear, GuiPaletteOwnCfg, .own = choice);
    (void)EMBED_CALL(cli_plugins_id_each.palette_each, CliPluginsIdEachCfg,
                     .id = preferences->palette_name[args->change->at], .each = window_token_each, .context = choice);
    preferences->color_first =
        EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = &choice->colors) -
        choice->colors.token_count;
}

// A token of the chosen plugin's palette made the color typed. It changes in the palette Preferences shows, and in the
// plugin's plugin.json under the reader's plugins folder. It also changes in the window's own tokens where the
// displayed file is of that plugin
EMBED_INLINE void window_plugin_color_set(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPaletteOwn *const choice = &window->palette_choice_own;
    const GuiPreferences *const preferences = &window->preferences;
    if (args->change->at < preferences->color_first)
    {
        return;
    }
    const unsigned int token = args->change->at - preferences->color_first;
    if (token >= choice->colors.token_count)
    {
        return;
    }
    const char *const id = preferences->palette_name[preferences->palette_chosen];
    const char *const name = choice->token[token].name;
    char value[GUI_PREFERENCES_TEXT];
    EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = choice, .at = args->change->at,
               .color = args->change->color);
    EMBED_CALL(gui_palette_size_color.value_text, GuiPaletteSizeColorCfg, .color = args->change->color, .text = value,
               .size = sizeof(value), .alpha_always = 1);
    (void)EMBED_CALL(cli_plugins_id_name_value.palette_set, CliPluginsIdNameValueCfg, .id = id, .name = name,
                     .value = value);
    if (cellul.eq(&(CatenaFinitaCfg){.src = window->tokens_id, .other = id, .cap = sizeof(window->tokens_id)}))
    {
        for (unsigned int at = 0u; at < window->palette_own.colors.token_count; at += 1u)
        {
            if (cellul.eq(&(CatenaFinitaCfg){
                    .src = window->palette_own.token[at].name, .other = name, .cap = GUI_PALETTE_TOKEN_NAME}))
            {
                window->palette_own.token[at].color = args->change->color;
            }
        }
        EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
    }
    window->preferences_pending = 1;
}

// what a key or a press changed in Preferences taken and saved in orior's folder
EMBED_INLINE void window_preference_change(const GuiWindowCtx *args)
{
    args->window->preferences_pending = 1;
    if (args->change->type == GUI_PREFERENCE_SLID)
    {
        EMBED_CALL(window_preference_slid, GuiWindowCtx, .window = args->window, .change = args->change);
    }
    else if (args->change->type == GUI_PREFERENCE_ACTED)
    {
        EMBED_CALL(window_preference_acted, GuiWindowCtx, .window = args->window, .change = args->change);
    }
    else if ((args->change->type == GUI_PREFERENCE_KEYED) || (args->change->type == GUI_PREFERENCE_UNKEYED))
    {
        EMBED_CALL(window_preference_keyed, GuiWindowCtx, .window = args->window, .change = args->change,
                   .on = args->change->type == GUI_PREFERENCE_KEYED);
    }
    else if (args->change->type == GUI_PREFERENCE_CLOSED)
    {
        // Preferences closed itself: it stays closed, and a toggle would open it again
        args->window->preferences.displayed = 0;
        args->window->preferences.entering = 0;
    }
    else if (args->change->type == GUI_PREFERENCE_STEPPED)
    {
        window_preference_step(args);
    }
    else if (args->change->type == GUI_PREFERENCE_TYPED)
    {
        window_preference_typed(args);
    }
    else if (args->change->type == GUI_PREFERENCE_PALETTE)
    {
        window_palette_choose(args);
    }
    else if ((args->change->type == GUI_PREFERENCE_COLORED) && (args->window->preferences.palette_chosen != 0u))
    {
        window_plugin_color_set(args);
    }
    else if ((args->change->type == GUI_PREFERENCE_COLORED) && (args->window->themes.cell != NULL) &&
             (args->window->theme_chosen < args->window->themes.count))
    {
        window_theme_colored(args);
    }
    else if (args->change->type == GUI_PREFERENCE_COLORED)
    {
        char name[GUI_PREFERENCES_TEXT];
        char key[GUI_PREFERENCES_TEXT + 16u];
        char value[GUI_PREFERENCES_TEXT];
        EMBED_CALL(gui_palette_at.name_name, GuiPaletteAtCfg, .palette = args->window->palette, .at = args->change->at,
                   .name = name, .size = sizeof(name));
        VerbaLinea line = {key, sizeof(key), 0ULL};
        mmgr_line_put(&line, GUI_WINDOW_COLOR_KEY);
        mmgr_line_put(&line, name);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(gui_palette_size_color.value_text, GuiPaletteSizeColorCfg, .color = args->change->color,
                   .text = value, .size = sizeof(value));
        EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = &args->window->palette_own,
                   .at = args->change->at, .color = args->change->color);
        EMBED_CALL(window_setting_save, GuiWindowCtx, .key = key, .value = value);
        EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = args->window, .on = 1);
    }
}

// the color of the palette's whose name follows `color.` in `key` set to the text `value`, where the text reads as a
// color other than the one located
void window_color_apply(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    const unsigned int colors =
        EMBED_CALL(gui_palette_length.name_count, GuiPaletteLengthCfg, .palette = window->palette);
    for (unsigned int at = 0u; at < colors; at += 1u)
    {
        char name[GUI_PREFERENCES_TEXT];
        EMBED_CALL(gui_palette_at.name_name, GuiPaletteAtCfg, .palette = window->palette, .at = at, .name = name,
                   .size = sizeof(name));
        if (!cellul.eq(&(CatenaFinitaCfg){
                .src = name, .other = args->key + sizeof(GUI_WINDOW_COLOR_KEY) - 1u, .cap = sizeof(name)}))
        {
            continue;
        }
        const GuiColor current =
            EMBED_CALL(gui_palette_at.name_color, GuiPaletteAtCfg, .palette = window->palette, .at = at);
        GuiColor color = 0u;
        if (EMBED_CALL(gui_palette_text.value_read, GuiPaletteTextCfg, .text_read = args->value,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = GUI_PREFERENCES_TEXT}),
                       .current = current, .color_pointer = &color) &&
            (color != current))
        {
            EMBED_CALL(gui_palette_own.name_set, GuiPaletteOwnCfg, .own = &window->palette_own, .at = at,
                       .color = color);
        }
        return;
    }
}

// The setting `key` at the text `value` taken into what the window draws with. These are the zoom, the language of the
// messages, the bar's and the editor's opacity, and less motion. Then a color of `color.`, and a command's own keys of
// `keys.`. The key of any other setting is the CLI's alone and changes nothing here
void window_setting_apply(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_ZOOM_KEY))
    {
        unsigned int zoom_percent = 0u;
        EMBED_CALL(window_percent_read, GuiWindowCtx, .value = args->value, .percent_out = &zoom_percent);
        (void)EMBED_CALL(gui_preferences.preference_zoom_step, GuiPreferencesCfg, .percent = zoom_percent,
                         .step_pointer = &values->zoom_step);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_LANGUAGE_KEY))
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        if (!cli_messages_locale(&(CliMessageCfg){.tag = args->value, .err_msg = &err_msg}) &&
            (mmgr_line_finish(&err_msg) != 0ULL))
        {
            cli_notice_post(&(CliNoticesCfg){.text = why, .failed = 1});
        }
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_BAR_KEY))
    {
        EMBED_CALL(window_percent_read, GuiWindowCtx, .value = args->value, .percent_out = &values->bar_percent);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_EDITOR_KEY))
    {
        EMBED_CALL(window_percent_read, GuiWindowCtx, .value = args->value, .percent_out = &values->editor_percent);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_REDUCE_KEY))
    {
        window->motion_saved = cellul.eq(&(CatenaFinitaCfg){.src = args->value, .other = "true", .cap = 8ULL});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_LATTICE_KEY))
    {
        // the lattice's clock stays still while the setting is on, and the dots stay where the setting found them
        window->lattice_frozen = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
        EMBED_CALL(window_motion_layout, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_STICKY_KEY))
    {
        cli_view_sticky_set(&(CliViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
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
        EMBED_CALL(gui_frame_displayed.toolbar, GuiFrameDisplayedCfg, .frame = &window->frame,
                   .displayed = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
        EMBED_CALL(window_reader_bar_follow, GuiWindowCtx, .window = window);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_FOCUS_FOLLOWS_KEY))
    {
        window->focus_follows = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_PAST_ENDS_KEY))
    {
        cli_view_past_ends_set(
            &(CliViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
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
        cli_view_comments_hidden_set(
            &(CliViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_WORD_WRAP_KEY))
    {
        cli_view_word_wrap_set(
            &(CliViewAtCfg){.on = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)});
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
        window->autohide_wanted = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_STRIP_EDGE_KEY))
    {
        // the window makes the strip's claim as it begins
        window->strip_edge = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SIDE_TABS_KEY))
    {
        EMBED_CALL(gui_frame_displayed.tabs_down, GuiFrameDisplayedCfg, .frame = &window->frame,
                   .displayed = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value));
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SYSTEM_TITLE_KEY))
    {
        // the view's thread orders the system's decorations before the first frame shows
        window->system_title = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value);
        EMBED_CALL(gui_frame_displayed.controls, GuiFrameDisplayedCfg, .frame = &window->frame,
                   .displayed = !window->system_title);
    }
    else if (EMBED_CALL(window_is, GuiWindowCtx, .name = args->key, .key = GUI_WINDOW_SCHEME_KEY))
    {
        // the themes, read after the settings, take the palette of the scheme
        window->scheme_chosen = EMBED_CALL(window_is, GuiWindowCtx, .name = args->value, .key = "light")
                                    ? GUI_SCHEME_LIGHT
                                    : GUI_SCHEME_DARK;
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
        const unsigned long long columns = EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = args->value,
                                                      .at = 0ULL, .size = size, .end = &end);
        cli_view_fill_set(&(CliViewAtCfg){.columns = ((size != 0ULL) && (end == size)) ? columns : 0ULL});
    }
    else if (cellul.starts(&(CatenaFinitaCfg){.src = args->key, .other = GUI_WINDOW_COLOR_KEY, .cap = 64ULL}))
    {
        EMBED_CALL(window_color_apply, GuiWindowCtx, .window = window, .key = args->key, .value = args->value);
    }
    else if (cellul.starts(&(CatenaFinitaCfg){.src = args->key, .other = GUI_WINDOW_STRIP_ICON_KEY, .cap = 64ULL}))
    {
        // a name that no tool has changes nothing
        const unsigned int tool =
            EMBED_CALL(window_tool_named, GuiWindowCtx, .name = args->key + sizeof(GUI_WINDOW_STRIP_ICON_KEY) - 1u);
        const unsigned int bit = (tool < g_gui_tools_count) ? (1u << tool) : 0u;
        window->frame.strip_hidden = EMBED_CALL(window_setting_on, GuiWindowCtx, .value = args->value)
                                         ? (window->frame.strip_hidden & ~bit)
                                         : (window->frame.strip_hidden | bit);
    }
    else if (cellul.starts(&(CatenaFinitaCfg){.src = args->key, .other = GUI_WINDOW_TOOL_DOCK_KEY, .cap = 64ULL}))
    {
        // a name that no tool has, or a word that no dock has, changes nothing
        EMBED_CALL(gui_side_menu.dock_set, GuiSideMenuCfg,
                   .at = EMBED_CALL(window_tool_named, GuiWindowCtx,
                                    .name = args->key + sizeof(GUI_WINDOW_TOOL_DOCK_KEY) - 1u),
                   .dock = EMBED_CALL(window_dock_named, GuiWindowCtx, .name = args->value));
    }
    else if (cellul.starts(&(CatenaFinitaCfg){.src = args->key, .other = GUI_WINDOW_KEYS_KEY, .cap = 64ULL}))
    {
        cli_commands_keys_own(
            &(CliMenusCfg){.command = args->key + sizeof(GUI_WINDOW_KEYS_KEY) - 1u, .keys = args->value});
    }
}

// the settings orior's folder saved, the CLI's `entries`, taken over the window's defaults one at a time
void window_settings_read(const GuiWindowCtx *args)
{
    GuiWindow *const window = args->window;
    GuiPreferenceValues *const values = &window->preference_values;
    values->zoom_step = GUI_PREFERENCE_ZOOM_DEFAULT_STEP;
    values->bar_percent = GUI_WINDOW_BAR_PERCENT;
    values->editor_percent = GUI_WINDOW_EDITOR_PERCENT;
    window->motion_saved = 0;
    window->lattice_frozen = 0;
    window->scroll_smooth = 1;
    window->autohide_wanted = 1;
    window->strip_edge = 0;
    window->frame.strip_hidden = 0u;
    for (unsigned int at = 0u; at < g_gui_tools_count; at += 1u)
    {
        EMBED_CALL(gui_side_menu.dock_set, GuiSideMenuCfg, .at = at, .dock = GUI_TOOL_DOCK_OWN);
    }
    window->scheme_chosen = GUI_SCHEME_DARK;
    window->scheme_follows = 0;
    window->type_hints = 0;
    window->parameter_hints = 0;
    window->editor.whitespace = 0;
    window->autosave = 0;
    window->autosave_ms = GUI_WINDOW_AUTOSAVE_DEFAULT_MS;
    // the messages take the locale of the system until a saved language takes its place
    EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = GUI_WINDOW_LANGUAGE_KEY, .value = "system");
    cli_view_sticky_set(&(CliViewAtCfg){.on = 1});
    cli_view_fill_set(&(CliViewAtCfg){.columns = 0ULL});
    window->operator_next_line = 0;
    for (unsigned int each = 0u; (args->entries != NULL) && (each < args->entries->count); each += 1u)
    {
        char key[CLI_NAME_MAX_LEN];
        char value[GUI_PREFERENCES_TEXT];
        if ((cli_state_entry_key(&(CliStateEntryCfg){
                 .entries = args->entries, .at = each, .out = key, .capacity = sizeof(key)}) != NULL) &&
            (cli_state_entry_text(&(CliStateEntryCfg){
                 .entries = args->entries, .at = each, .out = value, .capacity = sizeof(value)}) != NULL))
        {
            EMBED_CALL(window_setting_apply, GuiWindowCtx, .window = window, .key = key, .value = value);
        }
    }
    EMBED_CALL(window_preference_rows_read, GuiWindowCtx, .window = window, .entries = args->entries);
    if (window->themes.cell != NULL)
    {
        EMBED_CALL(window_themes_read, GuiWindowCtx, .window = window, .entries = args->entries);
    }
    else if (window_scheme(window) != GUI_SCHEME_DARK)
    {
        EMBED_CALL(window_palette_rebuild, GuiWindowCtx, .window = window);
    }
    EMBED_CALL(window_hints_want, GuiWindowCtx, .window = window);
    EMBED_CALL(window_settings_layout, GuiWindowCtx, .window = window, .on = 1);
}

static void window_preferences_resize_called(const GuiWindowWidthCfg *args)
{
    unsigned int width = args->width;
    unsigned int height = args->height;
    args->window->preferences_system_scale = args->system_scale;
    const int scale =
        (args->system_scale * (int)EMBED_CALL(gui_preferences_step.preference_zoom_percent, GuiPreferencesStepCfg,
                                              .step = args->window->preference_values.zoom_step)) /
        GUI_SCALE_ONE;
    EMBED_CALL(gui_preferences_width.resize, GuiPreferencesWidthCfg, .preferences = &args->window->preferences,
               .glyphs = &args->window->glyphs, .width = width, .height = height, .scale = scale);
    args->window->preferences_pending = 1;
    // The raster Preferences draws into, and the one its lattice draws into, each at the window's size. The block
    // commits their pages as far as that size reaches. A size past a segment of the block keeps the rasters as they
    // are. The pages go back as the window closes. No paint draws into the ground's rasters while the block makes them
    // again
    EMBED_CALL(window_ground_settled, GuiWindowCtx, .ground = &args->window->preferences_ground);
    GuiRaster drawn = args->window->preferences_raster;
    GuiRaster ground = args->window->preferences_ground_raster;
    GuiRaster ground_next = args->window->preferences_ground_next;
    if (!EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &drawn, .width = width, .height = height,
                    .part = GUI_BLOCK_PREFERENCES) ||
        !EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &ground, .width = width, .height = height,
                    .part = GUI_BLOCK_PREFERENCES_GROUND) ||
        !EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &ground_next, .width = width, .height = height,
                    .part = GUI_BLOCK_PREFERENCES_GROUND, .segment = 1u))
    {
        return;
    }
    args->window->preferences_raster = drawn;
    // Preferences' own lattice positioned over its window at its scale, as the main window's is over the main window
    args->window->preferences_ground_raster = ground;
    args->window->preferences_ground_next = ground_next;
    (void)EMBED_CALL(gui_background_raster.layout, GuiBackgroundRasterCfg, .now_ms = cli_clock_milliseconds(),
                     .background_fill = &args->window->preferences_ground,
                     .raster = &args->window->preferences_ground_raster,
                     .raster_next = &args->window->preferences_ground_next, .width = width, .height = height,
                     .scale = scale, .palette = args->window->palette);
}

void gui_window_preferences_resize(const GuiWindowWidthCfg *args)
{
    window_frames_taken();
    window_preferences_resize_called(args);
    window_frames_given();
}

void window_preferences_press(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    if (args->input->button != GUI_BUTTON_LEFT)
    {
        return;
    }
    GuiPreferenceChange change;
    (void)EMBED_CALL(gui_preferences_palette_change.press, GuiPreferencesPaletteChangeCfg,
                     .preferences = &window->preferences,
                     .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = window),
                     .x = args->input->x, .y = args->input->y, .change = &change, .time_ms = cli_clock_milliseconds());
    window->preferences_pending = 1;
    EMBED_CALL(window_preference_change, GuiWindowCtx, .window = window, .change = &change);
}

void window_preferences_move(const GuiInputHandlerCfg *args)
{
    GuiWindow *const window = args->window;
    if (window->preferences.sliding || window->preferences.scrolling)
    {
        // a slider or the scrollbar's thumb pressed: the pointer drags it
        GuiPreferenceChange change = {GUI_PREFERENCE_NOTHING, 0u, 0, 0, 0u, 0u};
        if (EMBED_CALL(gui_preferences_palette_change.slide, GuiPreferencesPaletteChangeCfg,
                       .preferences = &window->preferences,
                       .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = window),
                       .x = args->input->x, .y = args->input->y, .change = &change))
        {
            EMBED_CALL(window_preference_change, GuiWindowCtx, .window = window, .change = &change);
        }
        return;
    }
    args->window->preferences_pending =
        EMBED_CALL(gui_preferences_palette_change.move, GuiPreferencesPaletteChangeCfg,
                   .preferences = &args->window->preferences,
                   .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = args->window),
                   .x = args->input->x, .y = args->input->y) ||
        args->window->preferences_pending;
}

// the left button let go: the press on a slider or the scrollbar's thumb ends
void window_preferences_release(const GuiInputHandlerCfg *args)
{
    if (args->input->button != GUI_BUTTON_LEFT)
    {
        return;
    }
    GuiPreferenceChange change = {GUI_PREFERENCE_NOTHING, 0u, 0, 0, 0u, 0u};
    args->window->preferences_pending =
        EMBED_CALL(gui_preferences_palette_change.release, GuiPreferencesPaletteChangeCfg,
                   .preferences = &args->window->preferences,
                   .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = args->window),
                   .x = args->input->x, .y = args->input->y, .change = &change, .time_ms = cli_clock_milliseconds()) ||
        args->window->preferences_pending;
}

// the pointer gone from its window: nothing is under it
void window_preferences_leave(const GuiInputHandlerCfg *args)
{
    EMBED_CALL(window_preferences_move, GuiInputHandlerCfg, .window = args->window, .input = GUI_MOVED_INPUT(-1, -1));
}

void window_preferences_wheel(const GuiInputHandlerCfg *args)
{
    args->window->preferences_pending =
        EMBED_CALL(gui_preferences_palette.wheel, GuiPreferencesPaletteCfg, .preferences = &args->window->preferences,
                   .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = args->window),
                   .rows = args->input->rows) ||
        args->window->preferences_pending;
}

void window_preferences_key(const GuiInputHandlerCfg *args)
{
    GuiWindow *window = args->window;
    // the command's own keys close it from its own window as they open it from the main one
    CliItem item;
    if (cli_menus_keyed(&(CliMenusCfg){.name = args->input->name, .item = &item}) &&
        cellul.eq(&(CatenaFinitaCfg){.src = item.command, .other = "preferences", .cap = CLI_LABEL_MAX_LEN}))
    {
        EMBED_CALL(window_preferences_toggle, GuiWindowCtx, .window = window);
        return;
    }
    GuiPreferenceChange change;
    EMBED_CALL(gui_preferences_palette_name.key, GuiPreferencesPaletteNameCfg, .preferences = &window->preferences,
               .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = window),
               .name = args->input->name, .change = &change);
    EMBED_CALL(window_preference_change, GuiWindowCtx, .window = window, .change = &change);
}

void window_preferences_text(const GuiInputHandlerCfg *args)
{
    args->window->preferences_pending =
        EMBED_CALL(gui_preferences_size.type, GuiPreferencesSizeCfg, .preferences = &args->window->preferences,
                   .text = args->input->text, .size = args->input->size) ||
        args->window->preferences_pending;
}

static void window_preferences_hits_called(const GuiWindowHitsCfg *args)
{
    const GuiPreferences *const preferences = &args->window->preferences;
    CliViewHits *const hits = args->hits;
    hits->width = preferences->width;
    hits->height = preferences->height;
    hits->border =
        EMBED_CALL(gui_frame_pixels.scale, GuiFramePixelsCfg, .pixels = GUI_BORDER, .scale = preferences->scale);
    hits->minimize = (GuiRect){0, 0, 0, 0};
    hits->maximize = (GuiRect){0, 0, 0, 0};
    hits->close = (GuiRect){0, 0, 0, 0};
    // The close mark and each section's tab take their presses; the rest of the head moves the window. The head runs
    // from the window's top to the foot of the tabs' row
    hits->client[0] = EMBED_CALL(gui_preferences_row.close_rect, GuiPreferencesRowCfg, .preferences_read = preferences);
    hits->clients = 1u;
    GuiRect tab = {0, 0, 0, 0};
    for (unsigned int section = 0u; (section < GUI_PREFERENCES_SECTIONS) && (hits->clients < GUI_WINDOW_HIT_CLIENTS);
         section += 1u)
    {
        tab = EMBED_CALL(gui_preferences_palette_values.section_rect, GuiPreferencesPaletteValuesCfg,
                         .preferences_read = preferences, .at = section);
        hits->client[hits->clients] = tab;
        hits->clients += 1u;
    }
    // a client's sides are far inside what an int represents
    hits->caption = (GuiRect){0, 0, (int)preferences->width, tab.y + tab.height};
}

void gui_window_preferences_hits(const GuiWindowHitsCfg *args)
{
    window_frames_taken();
    window_preferences_hits_called(args);
    window_frames_given();
}

static unsigned int window_preferences_hit_called(const GuiWindowInputCfg *args)
{
    GuiRect client[GUI_WINDOW_HIT_CLIENTS];
    CliViewHits hits = {.client = client};
    EMBED_CALL(gui_window_table.preferences_hits, GuiWindowHitsCfg, .window = args->window_read, .hits = &hits);
    return cli_view_hit_of(&(CliViewThreadCfg){.hits = &hits, .x = args->input->x, .y = args->input->y});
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
    args->window->preferences_pending = 0;
    if (args->window->preferences_raster.pixels == NULL)
    {
        return;
    }
    args->window->preference_values.reduced = args->window->motion_still;
    // the lattice under the panes where its last layout was at the window's size, else none, with the deep color for
    // it
    const GuiRaster *const ground = &args->window->preferences_ground.raster;
    const int positioned = args->window->preferences_ground.positioned && (ground->pixels != NULL) &&
                           (ground->width == args->window->preferences_raster.width) &&
                           (ground->height == args->window->preferences_raster.height);
    EMBED_CALL(gui_preferences_palette_values.draw, GuiPreferencesPaletteValuesCfg,
               .preferences_read = &args->window->preferences, .raster = &args->window->preferences_raster,
               .glyphs = &args->window->glyphs,
               .palette = EMBED_CALL(window_preferences_palette, GuiWindowCtx, .window = args->window),
               .values = &args->window->preference_values, .ground = positioned ? ground : NULL,
               .buttons = &args->window->preferences.buttons, .time_ms = cli_clock_milliseconds());
}

void gui_window_preferences_draw(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_preferences_draw_called(args);
    window_frames_given();
}

static void window_preferences_close_called(const GuiWindowCfg *args)
{
    if (args->window->preferences.displayed)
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

// The rasters point at nothing, and no draw or paint reads them. The pages of their parts go back. The lattice keeps
// its instance and gives back its pages. A draw then waits for the next size of the window
static void window_preferences_given_called(const GuiWindowCfg *args)
{
    GuiWindow *const window = args->window;
    EMBED_CALL(window_ground_settled, GuiWindowCtx, .ground = &window->preferences_ground);
    window->preferences_raster = (GuiRaster){0};
    window->preferences_ground_raster = (GuiRaster){0};
    window->preferences_ground_next = (GuiRaster){0};
    EMBED_CALL(gui_block_part.given, GuiBlockPartCfg, .part = GUI_BLOCK_PREFERENCES, .segment = 0u);
    EMBED_CALL(gui_block_part.given, GuiBlockPartCfg, .part = GUI_BLOCK_PREFERENCES_GROUND, .segment = 0u);
    EMBED_CALL(gui_block_part.given, GuiBlockPartCfg, .part = GUI_BLOCK_PREFERENCES_GROUND, .segment = 1u);
    EMBED_CALL(gui_background.given, GuiBackgroundCfg, .background_fill = &window->preferences_ground,
               .now_ms = cli_clock_milliseconds());
}

void gui_window_preferences_given(const GuiWindowCfg *args)
{
    window_frames_taken();
    window_preferences_given_called(args);
    window_frames_given();
}
