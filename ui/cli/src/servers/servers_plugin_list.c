// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_plugin_list.c: the calls of servers_plugin_list.h, with the steps that only they take
#include "servers_plugin_list.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/container/container.h"
#include "../../../../includes/develop/servers/lsp.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/overseer.h"
#include "../../../../includes/program/machine/settings.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/keyed.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../builds/builds.h"
#include "../builds/compile_db.h"
#include "../code/python_paths.h"
#include "../code/schema.h"
#include "../machine/trust.h"
#include "../toolchains/checkers.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "embed_types.h"
#include "servers_changed.h"
#include "servers_checkers.h"
#include "servers_messages.h"

// the protocol's name of `language` for the plugin's server. It is its own where the server serves `*`, every language,
// and `ids` names no other for it. EMBED_NULL where it does not serve it
const char *servers_plugins_by_name(const ServersPluginsCtx *args)
{
    int every = 0;
    for (unsigned int at = 0u; at < args->plugin->languages; at += 1u)
    {
        if (cellul.eq(
                &(CatenaFinitaCfg){.src = args->plugin->language[at], .other = args->language, .cap = NAME_MAX_LEN}))
        {
            return args->plugin->named[at];
        }
        every = every || cellul.eq(&(CatenaFinitaCfg){.src = args->plugin->language[at], .other = "*", .cap = 2u});
    }
    return every ? args->language : EMBED_NULL;
}

// the languages of the plugin's `server` read into its place: each name, and its name in the protocol from `ids`
void servers_plugins_languages_read(const Json *json, unsigned int server, CliPluginServer *plugin)
{
    const unsigned int languages = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = server, .name = "languages");
    const unsigned int ids =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = server, .name = "ids");
    plugin->languages = 0u;
    unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                   .node = languages, .type = CFG_JSON_ARRAY)
                            ? json->node[languages].first
                            : JSON_NONE;
    while ((item != JSON_NONE) && (plugin->languages < SERVERS_LANGUAGES))
    {
        const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = item, .length_pointer = EMBED_NULL);
        const char *const named =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = (name != EMBED_NULL) ? EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                                 .json_read = json, .object = ids, .name = name)
                                                    : JSON_NONE,
                       .length_pointer = EMBED_NULL);
        if (name != EMBED_NULL)
        {
            (void)cellul.copy(
                &(CatenaFinitaCfg){.dst = plugin->language[plugin->languages], .src = name, .cap = NAME_MAX_LEN});
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = plugin->named[plugin->languages],
                                                 .src = (named != EMBED_NULL) ? named : name,
                                                 .cap = NAME_MAX_LEN});
            plugin->languages += 1u;
        }
        item = json->node[item].next;
    }
}

// The methods of the array `methods` of the server `server` in `json` into `names`, LSP_METHODS at most, and their
// count into `count`. A server with no array takes no method. 1, or 0 with why given where the member is no array of
// strings or it has more than LSP_METHODS
int servers_plugins_methods_read(const Json *json, unsigned int server, const char **names, unsigned int *count,
                                 VerbaLinea *err_msg)
{
    const unsigned int methods = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = server, .name = "methods");
    *count = 0u;
    if (methods == JSON_NONE)
    {
        return 1;
    }
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = methods,
                    .type = CFG_JSON_ARRAY))
    {
        mmgr_line_put(err_msg, command_line_message("servers-plugins.methods-plugin-server-not"));
        return 0;
    }
    for (unsigned int item = json->node[methods].first; item != JSON_NONE; item = json->node[item].next)
    {
        const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = item, .length_pointer = EMBED_NULL);
        if (name == EMBED_NULL)
        {
            mmgr_line_put(err_msg, command_line_message("servers-plugins.method-plugin-server-not"));
            return 0;
        }
        if (*count == LSP_METHODS)
        {
            command_line_message_put(
                &(MessageCfg){.id = "servers-plugins.methods-plugin-server-more",
                              .out = err_msg,
                              .number_names = (const char *const[]){"methods"},
                              .numbers = (const unsigned long long[]){(unsigned long long)(LSP_METHODS)},
                              .number_count = 1u});
            return 0;
        }
        names[*count] = name;
        *count += 1u;
    }
    return 1;
}

// a file that the editor has open, kept by its path with its text. The call runs in a job of the stores ring
void servers_plugins_open_kept(const EachKeyedEntryCfg *args)
{
    // Explicit cast reads the context as the files kept
    Keyed *const opened = (Keyed *)args->context;
    // the store holds the path beside the key, after the key's end. A path past the bound of a path is not a file
    // that the editor can open, and the hand-over leaves it out
    char path[PATH_MAX_LEN];
    if (args->entry.adjacent_size >= EMBED_SIZEOF(path))
    {
        return;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                 .offset = (embed_word)(args->entry.key_size + 1u),
                                                                 .dst = path,
                                                                 .bytes = (embed_word)args->entry.adjacent_size});
    path[args->entry.adjacent_size] = '\0';
    (void)EMBED_CALL(keyed_key_adjacent.put, KeyedKeyAdjacentCfg, .keyed_out = opened, .key = path,
                     .adjacent_value = "", .text_cell = args->entry.cell, .text_at = args->entry.text_at,
                     .size_value = args->entry.text_size);
}
