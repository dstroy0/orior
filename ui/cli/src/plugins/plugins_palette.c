// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins_palette.c: a language plugin's palette, the color that each of its grammar's token names takes. The call
// reads it from the settings that the plugins module keeps for the plugin under its id. It passes it out one color at
// a time
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"

// The plugin sought: where each color goes, and whether the plugin carries a palette
typedef struct
{
    PluginColorEach each;
    void *context;
    int found;
} PaletteNeedle;

// the `palette` object of a plugin's tree, JSON_NONE where the plugin has no tree or carries no palette
EMBED_INLINE unsigned int cli_palette_object(const Plugin *plugin)
{
    if (plugin->json == EMBED_NULL)
    {
        return JSON_NONE;
    }
    const unsigned int palette = EMBED_CALL(plugins_setting_table.setting, PluginsSettingCfg, .json = plugin->json,
                                            .node = plugin->root, .key = "palette");
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = plugin->json, .node = palette,
                      .type = CFG_JSON_OBJECT)
               ? palette
               : JSON_NONE;
}

// each member of the plugin's `palette` object whose value is a string passed on as a color, in the order the plugin
// writes them
static void cli_palette_each(const EachPluginCfg *args)
{
    PaletteNeedle *const needle = (PaletteNeedle *)args->context;
    const Json *const json = args->plugin->json;
    const unsigned int palette = cli_palette_object(args->plugin);
    if (palette == JSON_NONE)
    {
        return;
    }
    needle->found = 1;
    for (unsigned int member = json->node[palette].first; member != JSON_NONE; member = json->node[member].next)
    {
        const char *const value = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                             .json_read = json, .node = member, .length_pointer = EMBED_NULL);
        if (value != EMBED_NULL)
        {
            needle->each(&(PluginColorCfg){
                .context = needle->context, .name = json->text + json->node[member].key, .value = value});
        }
    }
}

int plugins_palette_each(const PluginsIdEachCfg *args)
{
    // the reader's copy of the plugin, where one exists, takes the place of the one that comes with orior
    PaletteNeedle needle = {args->each, args->context, 0};
    (void)EMBED_CALL(plugins_settings_of_table.of, PluginsSettingsOfCfg, .id = args->id, .each = cli_palette_each,
                     .context = &needle);
    return needle.found;
}

// each plugin with a palette passed on by its id
static void cli_palettes_each(const EachPluginCfg *args)
{
    const PluginsEachIdCfg *const asked = (const PluginsEachIdCfg *)args->context;
    if (cli_palette_object(args->plugin) != JSON_NONE)
    {
        asked->each(&(PluginIdCfg){.context = asked->context, .id = args->plugin->id});
    }
}

void plugins_palettes_each(const PluginsEachIdCfg *args)
{
    EMBED_CALL(plugins_each_table.each, PluginsEachCfg, .each = cli_palettes_each, .context = (void *)(embed_word)args);
}

// The plugin's kept tree written whole as the reader's plugin.json, through the plugins module's writer, in place of
// the one there. `written` is 1, or 0 where the plugin has no tree or the writer refuses
static void cli_palette_file_write(const EachPluginCfg *args)
{
    int *const written = (int *)args->context;
    char dir[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    *written =
        (args->plugin->json != EMBED_NULL) && EMBED_CALL(folder_internal.home_plugins, FolderCtx, .folder_out = dir) &&
        EMBED_CALL(plugins_json_write_table.write, PluginsJsonWriteCfg, .json = args->plugin->json,
                   .plugin = args->plugin->root, .dir = dir, .replace = 1, .folder = folder, .err_msg = &err_msg);
}

int plugins_palette_set(const PluginsIdNameValueCfg *args)
{
    // the color changes in the kept settings first, and the call then writes the reader's plugin.json from them
    if (!EMBED_CALL(plugins_setting_set_table.set, PluginsSettingSetCfg, .id = args->id, .object = "palette",
                    .name = args->name, .value = args->value))
    {
        return 0;
    }
    int written = 0;
    (void)EMBED_CALL(plugins_settings_of_table.of, PluginsSettingsOfCfg, .id = args->id, .each = cli_palette_file_write,
                     .context = &written);
    return written;
}
