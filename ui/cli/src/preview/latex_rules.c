// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_rules.c: the rules of LaTeX as the language plugin of the text gives them. The plugin's typeset section holds
// them. Its tables commands and environments hold rows: a name, the action of the engine that it takes, and the values
// that the action reads. Its kernel is the text that LaTeX reads before a document. Its classes and packages hold the
// text that each class and each package reads where the document loads it. Each such text is an array of lines of TeX.
// Its fonts hold the families of the faces that the text sets in (latex_faces.c).
//
// The plugins module keeps the plugin's tree. Each read here walks that tree, and keeps none of it
#include "latex_internal.h"

#include "../plugins/plugins.h"

// The read that one walk of a plugin makes. It names the table, and the member of it that the walk reads, NULL for the
// table itself. Then the call for each row and its context, and the count of rows passed. Last, the text of the lines
// read, its capacity, and the bytes that the lines take
typedef struct
{
    const char *table;
    const char *name;
    unsigned int name_length;
    void (*each)(const LatexRow *row, void *context);
    void *context;
    unsigned int rows;
    char *out;
    unsigned long long capacity;
    unsigned long long bytes;
} RulesRead;

// the node of the typeset section of `json` that the table `table` is, CLI_JSON_NONE where the section has none
static unsigned int rules_table(const CliJson *json, unsigned int root, const char *table)
{
    char key[LATEX_NAME];
    VerbaLinea line = {key, sizeof(key), 0ULL};
    mmgr_line_put(&line, "typeset.");
    mmgr_line_put(&line, table);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return CLI_JSON_NONE;
    }
    return EMBED_CALL(cli_plugins_setting_table.setting, CliPluginsSettingCfg, .json = json, .node = root, .key = key);
}

// the text of the string or the number `node` into `text_out` and `length_out`, empty for any other node
static void rules_text(const CliJson *json, unsigned int node, const char **text_out, unsigned int *length_out)
{
    *text_out = "";
    *length_out = 0u;
    if ((node == CLI_JSON_NONE) ||
        ((json->node[node].type != CFG_JSON_STRING) && (json->node[node].type != CFG_JSON_NUMBER)))
    {
        return;
    }
    *text_out = json->text + json->node[node].text;
    // a text of a plugin's rule is far shorter than four gigabytes
    *length_out = (unsigned int)json->node[node].length;
}

// The member of the object `object` whose key is the name of the read, CLI_JSON_NONE where none is
static unsigned int rules_member(const CliJson *json, unsigned int object, const RulesRead *read)
{
    if ((object == CLI_JSON_NONE) || (json->node[object].type != CFG_JSON_OBJECT))
    {
        return CLI_JSON_NONE;
    }
    for (unsigned int member = json->node[object].first; member != CLI_JSON_NONE; member = json->node[member].next)
    {
        const char *const key = json->text + json->node[member].key;
        if ((cellul.len(&(CatenaFinitaCfg){.src = key, .cap = LATEX_NAME}) == read->name_length) &&
            (memor.cmp(&(MemoriaCfg){.src = key, .other = read->name, .bytes = read->name_length}) == 0))
        {
            return member;
        }
    }
    return CLI_JSON_NONE;
}

// each row of the table of the read passed to its call
static void rules_rows_each(const CliEachPluginCfg *args)
{
    RulesRead *const read = (RulesRead *)args->context;
    const CliJson *const json = args->plugin->json;
    if (json == NULL)
    {
        return;
    }
    const unsigned int table = rules_table(json, args->plugin->root, read->table);
    if ((table == CLI_JSON_NONE) || (json->node[table].type != CFG_JSON_ARRAY))
    {
        return;
    }
    for (unsigned int row = json->node[table].first; row != CLI_JSON_NONE; row = json->node[row].next)
    {
        if (json->node[row].type != CFG_JSON_ARRAY)
        {
            continue;
        }
        LatexRow made;
        unsigned int cell = json->node[row].first;
        for (unsigned int at = 0u; at < LATEX_ROW_TEXTS; at += 1u)
        {
            rules_text(json, cell, &made.text[at], &made.length[at]);
            cell = (cell != CLI_JSON_NONE) ? json->node[cell].next : CLI_JSON_NONE;
        }
        read->each(&made, read->context);
        read->rows += 1u;
    }
}

// the lines of the text that the read names written after each other, each with a newline after it
static void rules_lines_each(const CliEachPluginCfg *args)
{
    RulesRead *const read = (RulesRead *)args->context;
    const CliJson *const json = args->plugin->json;
    if (json == NULL)
    {
        return;
    }
    const unsigned int table = rules_table(json, args->plugin->root, read->table);
    const unsigned int lines = (read->name == NULL) ? table : rules_member(json, table, read);
    if ((lines == CLI_JSON_NONE) || (json->node[lines].type != CFG_JSON_ARRAY))
    {
        return;
    }
    // The bytes count from 0. The rows go to 1 where the text is there, so that an empty text is not a text that the
    // plugin lacks
    read->bytes = 0ULL;
    for (unsigned int line = json->node[lines].first; line != CLI_JSON_NONE; line = json->node[line].next)
    {
        const char *text = NULL;
        unsigned int length = 0u;
        rules_text(json, line, &text, &length);
        if ((read->out != NULL) && (read->bytes + length + 1ULL <= read->capacity))
        {
            memor.cpy(&(MemoriaCfg){.dst = read->out + read->bytes, .src = text, .bytes = length});
            read->out[read->bytes + length] = '\n';
        }
        read->bytes += (unsigned long long)length + 1ULL;
    }
    read->rows = 1u;
}

unsigned int latex_rows_read(const LatexRowsCfg *args)
{
    if (g_cli_latex.plugin == NULL)
    {
        return 0u;
    }
    RulesRead read = {.table = args->table, .each = args->each, .context = args->context};
    (void)EMBED_CALL(cli_plugins_settings_of_table.of, CliPluginsSettingsOfCfg, .id = g_cli_latex.plugin,
                     .each = rules_rows_each, .context = &read);
    return read.rows;
}

int latex_lines_read(const LatexLinesCfg *args)
{
    *args->bytes_out = 0ULL;
    if (g_cli_latex.plugin == NULL)
    {
        return 0;
    }
    RulesRead read = {.table = args->table,
                      .name = args->name,
                      .name_length = args->name_length,
                      .out = args->out,
                      .capacity = args->capacity};
    (void)EMBED_CALL(cli_plugins_settings_of_table.of, CliPluginsSettingsOfCfg, .id = g_cli_latex.plugin,
                     .each = rules_lines_each, .context = &read);
    *args->bytes_out = read.bytes;
    return read.rows != 0u;
}

// the folder of the plugin passed, copied into the text of the context, where it has one that fits
static void rules_folder_each(const CliEachPluginCfg *args)
{
    char *const folder = (char *)args->context;
    folder[0] = '\0';
    if (args->plugin->folder == NULL)
    {
        return;
    }
    VerbaLinea line = {folder, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->plugin->folder);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        folder[0] = '\0';
    }
}

int latex_plugin_folder(char *folder_out)
{
    folder_out[0] = '\0';
    if (g_cli_latex.plugin != NULL)
    {
        (void)EMBED_CALL(cli_plugins_settings_of_table.of, CliPluginsSettingsOfCfg, .id = g_cli_latex.plugin,
                         .each = rules_folder_each, .context = folder_out);
    }
    return folder_out[0] != '\0';
}
