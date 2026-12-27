// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_checkers.c: the calls of servers_checkers.h, with the steps that only they take
#include "servers_checkers.h"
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
#include "servers_messages.h"

#define CLI_SERVERS_CHECKERS_PARTS ", \t\n\v\f\r"

static void checkers_named_put(CliServersCheckersRead *read, const char *name, unsigned long long length);

// the key that counts a run: the file's key and the checker's id
void servers_checkers_run_key(const ServersCheckersCtx *args)
{
    VerbaLinea line = {args->joined, args->capacity, 0ULL};
    mmgr_line_put(&line, args->key);
    mmgr_line_ch(&line, '\n');
    mmgr_line_put(&line, args->id);
    (void)mmgr_line_finish(&line);
}

// a path copied into a buffer with room for PATH_MAX_LEN
void servers_checkers_path_copy(const ServersCheckersCtx *args)
{
    VerbaLinea line = {args->into, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->path);
    (void)mmgr_line_finish(&line);
}

// the checker that `length` bytes of `name` name put once among those read, where one is
static void checkers_named_put(CliServersCheckersRead *read, const char *name, unsigned long long length)
{
    char named[NAME_MAX_LEN];
    char id[NAME_MAX_LEN];
    if ((length == 0ULL) || (length >= EMBED_SIZEOF(named)) || (read->count == SERVERS_CHECKERS))
    {
        return;
    }
    // a name below NAME_MAX_LEN bytes, as checked above
    memor.cpy(&(MemoriaCfg){.dst = named, .src = name, .bytes = (embed_word)length});
    named[length] = '\0';
    if (!EMBED_CALL(cli_checkers_name.by_name, CliCheckersNameCfg, .name = named, .id_out = id))
    {
        return;
    }
    for (unsigned int at = 0u; at < read->count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = read->id[at], .other = id, .cap = NAME_MAX_LEN}))
        {
            return;
        }
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = read->id[read->count], .src = id, .cap = NAME_MAX_LEN});
    read->count += 1u;
}

// each name of `size` bytes of `names`, which commas or white space part, put among those read
void servers_checkers_names_put(CliServersCheckersRead *read, const char *names, unsigned long long size)
{
    unsigned long long at = 0ULL;
    while (at < size)
    {
        const unsigned long long start = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = names,
                                                    .at = at, .size = size, .set = CLI_SERVERS_CHECKERS_PARTS);
        const unsigned long long stop = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = names,
                                                   .at = start, .size = size, .set = CLI_SERVERS_CHECKERS_PARTS);
        checkers_named_put(read, names + start, stop - start);
        // A name starts past a part at `at`, or at `at` and takes its byte. Thus `stop` always passes `at`
        at = (stop > at) ? stop : size; // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
    }
}

// the names of the reader's own settings.json put among those read: each string of a list, or a string's names
void servers_checkers_own_put(CliServersCheckersRead *read)
{
    const Json *const json = &read->reader.json;
    const unsigned int value =
        (read->reader.files != 0u)
            ? EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                         .object = read->reader.values[read->reader.files - 1u], .name = CLI_SERVERS_CHECKERS_KEY)
            : JSON_NONE;
    const int list = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = value,
                                .type = CFG_JSON_ARRAY);
    unsigned int item = list ? json->node[value].first : value;
    while (item != JSON_NONE)
    {
        unsigned long long length = 0ULL;
        const char *const named = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                             .json_read = json, .node = item, .length_pointer = &length);
        if (named != EMBED_NULL)
        {
            servers_checkers_names_put(read, named, length);
        }
        item = list ? json->node[item].next : JSON_NONE;
    }
}

// the diagnostics `gathered`, `size` bytes, those on the lines `first` to `last` put after those the file has
void servers_check_one_window_save(const ServersCheckOneCtx *args)
{
    unsigned long long size = args->size;
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char quiet[256];
    VerbaLinea ignored = {quiet, EMBED_SIZEOF(quiet), 0ULL};
    const unsigned int array = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                          .json = &json, .text = args->gathered, .size = size, .nodes_more = 0u,
                                          .text_more = 0ULL, .err_msg = &ignored, .owner = g_servers_owner);
    for (unsigned int one = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                       .node = array, .type = CFG_JSON_ARRAY)
                                ? json.node[array].first
                                : JSON_NONE;
         one != JSON_NONE; one = json.node[one].next)
    {
        const unsigned int range = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                              .object = one, .name = "range");
        const TextPosition start =
            EMBED_CALL(servers_json_node_otherwise_internal.place, ServersJsonNodeOtherwiseCtx, .json = &json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = range, .name = "start"));
        if ((start.line < args->first) || (start.line > args->last))
        {
            continue;
        }
        mmgr_line_put(&args->sliced->all.line, args->sliced->written ? "," : "");
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &json, .node = one,
                   .out = &args->sliced->all.line, .indent = 0u, .sorted = 0);
        args->sliced->written = 1;
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
}
