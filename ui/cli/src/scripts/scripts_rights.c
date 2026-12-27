// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scripts_rights.c: the rights of a script plugin (scripts.h). The plugin's plugin.json lists the patterns of the
// tree's files that it reads and writes, and the hosts that it reaches. It also lists the keys of the secrets that it
// keeps, and the programs that it asks orior to start.
//
// A pattern reads as a line of a `.gitignore` reads (text/patterns.h). A host that starts with `*.` names each host
// under it, and a key `*` names every key. A program name is whole, with no pattern. The reader answers once for each
// right of each plugin, and plugin_state/<id>.rights.json keeps the answers
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../text/patterns.h"
#include "scripts_internal.h"

// the most items of one list of a plugin.json, and the most bytes of one item with its end
#define CLI_SCRIPTS_RIGHTS_ITEMS 64u
#define CLI_SCRIPTS_RIGHTS_ITEM 256u

// The names of the rights, as plugin.json and the store write them. Then the names of the answers in the store, each
// at the place of its value
static const char *const s_rights[CLI_SCRIPTS_RIGHTS] = {"reads", "writes", "reaches", "secrets", "starts"};
static const char *const s_answers[3] = {"unasked", "refused", "allowed"};

// One list of a plugin.json: the right that it is of, its items, each with its end, and how many it has
typedef struct
{
    unsigned int right;
    char item[CLI_SCRIPTS_RIGHTS_ITEMS][CLI_SCRIPTS_RIGHTS_ITEM];
    const char *line[CLI_SCRIPTS_RIGHTS_ITEMS];
    unsigned int items;
} ScriptsRightsList;

typedef struct
{
    const char *pattern;
    const char *name;
    const char *id;
    char *path_out;
    VerbaLinea *err_msg;
} ScriptsRightsCtx;

// the list of one right read from a plugin's kept settings, as plugins_settings_of passes the plugin. An item past
// CLI_SCRIPTS_RIGHTS_ITEM bytes names nothing
static void rights_list_read(const EachPluginCfg *args)
{
    ScriptsRightsList *const list = (ScriptsRightsList *)args->context;
    const Json *const json = args->plugin->json;
    int more = 1;
    while (more && (list->items < CLI_SCRIPTS_RIGHTS_ITEMS))
    {
        char key[32];
        VerbaLinea keyed = {key, EMBED_SIZEOF(key), 0ULL};
        mmgr_line_put(&keyed, s_rights[list->right]);
        mmgr_line_put(&keyed, ".");
        mmgr_line_decimal(&keyed, list->items, 1u);
        (void)mmgr_line_finish(&keyed);
        const unsigned int node = EMBED_CALL(plugins_setting_table.setting, PluginsSettingCfg, .json = json,
                                             .node = args->plugin->root, .key = key);
        unsigned long long length = 0ULL;
        const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = node, .length_pointer = &length);
        more = (text != EMBED_NULL) && (length < CLI_SCRIPTS_RIGHTS_ITEM);
        if (more)
        {
            (void)memor.cpy(&(MemoriaCfg){.dst = list->item[list->items], .src = text, .bytes = (embed_word)length});
            list->item[list->items][length] = '\0';
            list->line[list->items] = list->item[list->items];
            list->items += 1u;
        }
    }
}

// whether the host pattern `pattern` names the host `name`, the case of each letter aside
EMBED_INLINE int rights_host(const ScriptsRightsCtx *args)
{
    const unsigned long long host = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_SCRIPTS_RIGHTS_ITEM});
    if (!cellul.starts(&(CatenaFinitaCfg){.src = args->pattern, .other = "*.", .cap = CLI_SCRIPTS_RIGHTS_ITEM}))
    {
        return cellul.eq(
            &(CatenaFinitaCfg){.src = args->name, .other = args->pattern, .cap = CLI_SCRIPTS_RIGHTS_ITEM, .ci = 1});
    }
    // the pattern's `.` and what follows it end the host, after one character of the host at least
    const char *const under = args->pattern + 1;
    const unsigned long long tail = cellul.len(&(CatenaFinitaCfg){.src = under, .cap = CLI_SCRIPTS_RIGHTS_ITEM});
    return (host > tail) &&
           cellul.eq(&(CatenaFinitaCfg){
               .src = args->name + (host - tail), .other = under, .cap = CLI_SCRIPTS_RIGHTS_ITEM, .ci = 1});
}

// whether `name` is a path inside the tree: no `/` at its start, no `\` or `:` in it, and no name `.` or `..`
EMBED_INLINE int rights_inside(const ScriptsRightsCtx *args)
{
    const char *const name = args->name;
    int inside = (name[0] != '\0') && (name[0] != '/');
    unsigned long long from = 0ULL;
    unsigned long long at = 0ULL;
    while (inside && (at < PATH_MAX_LEN))
    {
        const char letter = name[at];
        inside = (letter != '\\') && (letter != ':');
        if ((letter == '/') || (letter == '\0'))
        {
            const unsigned long long length = at - from;
            inside = inside && (length != 0ULL) && !((length == 1ULL) && (name[from] == '.')) &&
                     !((length == 2ULL) && (name[from] == '.') && (name[from + 1ULL] == '.'));
            from = at + 1ULL;
        }
        at = (letter == '\0') ? PATH_MAX_LEN : (at + 1ULL);
    }
    return inside;
}

int cli_scripts_rights_named(const CliScriptsRightsCfg *args)
{
    if ((args->right >= CLI_SCRIPTS_RIGHTS) || (args->name == EMBED_NULL) || (args->id == EMBED_NULL))
    {
        return 0;
    }
    ScriptsRightsList *const list =
        (ScriptsRightsList *)g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(ScriptsRightsList), g_scripts_owner);
    if (list == EMBED_NULL)
    {
        return 0;
    }
    list->right = args->right;
    list->items = 0u;
    (void)EMBED_CALL(plugins_settings_of_table.of, PluginsSettingsOfCfg, .id = args->id, .each = rights_list_read,
                     .context = list);
    int named = 0;
    if (args->right == CLI_SCRIPTS_REACHES)
    {
        unsigned int at = 0u;
        while (!named && (at < list->items))
        {
            named = EMBED_CALL(rights_host, ScriptsRightsCtx, .pattern = list->item[at], .name = args->name);
            at += 1u;
        }
    }
    else if (args->right == CLI_SCRIPTS_STARTS)
    {
        unsigned int at = 0u;
        while (!named && (at < list->items))
        {
            named = cellul.eq(
                &(CatenaFinitaCfg){.src = list->item[at], .other = args->name, .cap = CLI_SCRIPTS_RIGHTS_ITEM});
            at += 1u;
        }
    }
    else if (args->right == CLI_SCRIPTS_SECRETS)
    {
        unsigned int at = 0u;
        while (!named && (at < list->items))
        {
            named = cellul.eq(&(CatenaFinitaCfg){.src = list->item[at], .other = "*", .cap = 2u}) ||
                    cellul.eq(
                        &(CatenaFinitaCfg){.src = list->item[at], .other = args->name, .cap = CLI_SCRIPTS_RIGHTS_ITEM});
            at += 1u;
        }
    }
    else if ((list->items > 0u) && EMBED_CALL(rights_inside, ScriptsRightsCtx, .name = args->name))
    {
        CliPatterns *const patterns =
            (CliPatterns *)g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(CliPatterns), g_scripts_owner);
        if (patterns != EMBED_NULL)
        {
            EMBED_CALL(cli_patterns_lines.read_set, CliPatternsLinesCfg, .lines = list->line, .count = list->items,
                       .patterns_out = patterns);
            // a set's read turns each pattern about: a path in the set is one that the patterns do not hide
            named = !EMBED_CALL(cli_patterns.empty, CliPatternsCfg, .patterns = patterns) &&
                    !EMBED_CALL(cli_patterns_path.hides, CliPatternsPathCfg, .patterns = patterns, .path = args->name,
                                .dir = 0);
        }
        g_platform_guard->buf_release(patterns, g_scripts_owner);
    }
    g_platform_guard->buf_release(list, g_scripts_owner);
    return named;
}

// the path of the plugin's store into `path_out`, sized for PATH_MAX_LEN: 1, or 0 with why given
EMBED_INLINE int rights_store(const ScriptsRightsCtx *args)
{
    char name[NAME_MAX_LEN + 16u];
    VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&named, args->id);
    mmgr_line_put(&named, ".rights.json");
    return (mmgr_line_finish(&named) != 0ULL) &&
           EMBED_CALL(cli_scripts_internal.path, CliScriptsPathCtx, .leaf = "plugin_state", .name = name,
                      .path_out = args->path_out, .err_msg = args->err_msg);
}

unsigned int cli_scripts_rights_answer(const CliScriptsRightsCfg *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    char path[PATH_MAX_LEN];
    if ((args->right >= CLI_SCRIPTS_RIGHTS) || (args->id == EMBED_NULL) ||
        !EMBED_CALL(rights_store, ScriptsRightsCtx, .id = args->id, .path_out = path, .err_msg = &err_msg))
    {
        return CLI_SCRIPTS_UNASKED;
    }
    Json json;
    const unsigned int root =
        EMBED_CALL(json_tree_err_msg.json_file_alloc, JsonTreeErrMsgCfg, .json = &json, .path = path, .nodes_more = 0u,
                   .text_more = 0ULL, .err_msg = &err_msg, .owner = g_scripts_owner);
    const unsigned int node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                         .object = root, .name = s_rights[args->right]);
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                        .node = node, .length_pointer = EMBED_NULL);
    unsigned int answer = CLI_SCRIPTS_UNASKED;
    unsigned int at = CLI_SCRIPTS_REFUSED;
    while ((text != EMBED_NULL) && (answer == CLI_SCRIPTS_UNASKED) && (at <= CLI_SCRIPTS_ALLOWED))
    {
        answer = cellul.eq(&(CatenaFinitaCfg){.src = text, .other = s_answers[at], .cap = 16u}) ? at : answer;
        at += 1u;
    }
    if (root != JSON_NONE)
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    }
    return answer;
}

int cli_scripts_rights_answer_set(const CliScriptsRightsCfg *args)
{
    if ((args->right >= CLI_SCRIPTS_RIGHTS) || (args->answer > CLI_SCRIPTS_ALLOWED) || (args->id == EMBED_NULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("scripts-rights.no-such-right-answer"));
        return 0;
    }
    unsigned int answers[CLI_SCRIPTS_RIGHTS];
    unsigned int right = 0u;
    while (right < CLI_SCRIPTS_RIGHTS)
    {
        answers[right] = (right == args->right) ? args->answer
                                                : EMBED_CALL(cli_scripts_rights.answer, CliScriptsRightsCfg,
                                                             .id = args->id, .right = right);
        right += 1u;
    }
    char text[128];
    VerbaLinea store = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&store, "{");
    right = 0u;
    while (right < CLI_SCRIPTS_RIGHTS)
    {
        mmgr_line_put(&store, (right == 0u) ? "\"" : ",\"");
        mmgr_line_put(&store, s_rights[right]);
        mmgr_line_put(&store, "\":\"");
        mmgr_line_put(&store, s_answers[answers[right]]);
        mmgr_line_put(&store, "\"");
        right += 1u;
    }
    mmgr_line_put(&store, "}\n");
    char path[PATH_MAX_LEN];
    if (!mmgr_line_ok(&store) ||
        !EMBED_CALL(rights_store, ScriptsRightsCtx, .id = args->id, .path_out = path, .err_msg = args->err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(path_bytes_internal.private_file_write, PathBytesCtx, .path = path,
                    .bytes = (const unsigned char *)text, .size = store.at, .fresh = 1))
    {
        mmgr_line_put(args->err_msg, command_line_message("scripts-rights.cannot-write-answer-into"));
        return 0;
    }
    return 1;
}

unsigned int cli_scripts_rights_declared(const CliScriptsRightsCfg *args)
{
    if (args->id == EMBED_NULL)
    {
        return 0u;
    }
    ScriptsRightsList *const list =
        (ScriptsRightsList *)g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(ScriptsRightsList), g_scripts_owner);
    if (list == EMBED_NULL)
    {
        return 0u;
    }
    unsigned int declared = 0u;
    for (unsigned int right = 0u; right < CLI_SCRIPTS_RIGHTS; right += 1u)
    {
        list->right = right;
        list->items = 0u;
        (void)EMBED_CALL(plugins_settings_of_table.of, PluginsSettingsOfCfg, .id = args->id, .each = rights_list_read,
                         .context = list);
        declared |= (list->items > 0u) ? (1u << right) : 0u;
    }
    g_platform_guard->buf_release(list, g_scripts_owner);
    return declared;
}

const char *cli_scripts_rights_right_name(const CliScriptsRightsCfg *args)
{
    return (args->right < CLI_SCRIPTS_RIGHTS) ? s_rights[args->right] : "";
}

// The plugin passed on by its id where its plugin.json declares a right. A plugin declares a right where the first item
// of its list is a string
static void rights_plugin_each(const EachPluginCfg *args)
{
    const PluginsEachIdCfg *const asked = (const PluginsEachIdCfg *)args->context;
    int declares = 0;
    unsigned int right = 0u;
    while (!declares && (args->plugin->json != EMBED_NULL) && (right < CLI_SCRIPTS_RIGHTS))
    {
        char key[32];
        VerbaLinea keyed = {key, EMBED_SIZEOF(key), 0ULL};
        mmgr_line_put(&keyed, s_rights[right]);
        mmgr_line_put(&keyed, ".0");
        (void)mmgr_line_finish(&keyed);
        const unsigned int node = EMBED_CALL(plugins_setting_table.setting, PluginsSettingCfg,
                                             .json = args->plugin->json, .node = args->plugin->root, .key = key);
        declares = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->plugin->json,
                              .node = node, .length_pointer = EMBED_NULL) != EMBED_NULL;
        right += 1u;
    }
    if (declares)
    {
        asked->each(&(PluginIdCfg){.context = asked->context, .id = args->plugin->id});
    }
}

void cli_scripts_rights_plugins_each(const PluginsEachIdCfg *args)
{
    EMBED_CALL(plugins_each_table.each, PluginsEachCfg, .each = rights_plugin_each,
               .context = (void *)(embed_word)args);
}
