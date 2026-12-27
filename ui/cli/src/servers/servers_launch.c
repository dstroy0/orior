// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_launch.c: the calls of servers_launch.h, with the steps that only they take
#include "servers_launch.h"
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
#include "servers_plugin_list.h"

// how many folders below the top a search for projects goes. Also the bytes that the call writes the projects found and
// a server's options in
#define CLI_SERVERS_PROJECT_DEPTH 6u

#define CLI_SERVERS_FOUND_CAPACITY (1ULL << 20u)

// The search for projects: the file name to look for, the folder read and its depth, and the projects found. Their
// paths go one after another, each with its zero after it, in a line, with their count
typedef struct
{
    const char *name;
    const char *at;
    unsigned int at_depth;
    PlatformText found;
    unsigned int count;
} CliServersProjects;

EMBED_INLINE int start_box_list(const ServersStartCtx *args);
EMBED_INLINE void start_string(const ServersStartCtx *args);
EMBED_INLINE void start_json(const ServersStartCtx *args);
EMBED_INLINE void start_spec(const ServersStartCtx *args);
static void launch_project_entry(const EachNameIsFolderCfg *args);

// The folders of the list `name` of the box at `object`, a map by system, copied into `rows`, their count into
// `row_count`. 1, or 0 where the list names more than BOX_MORE
EMBED_INLINE int start_box_list(const ServersStartCtx *args)
{
    ToolchainsPaths folders = {EMBED_NULL, 0u, 0u};
    (void)EMBED_CALL(toolchains_json_count.folders_for, ToolchainsJsonCountCfg, .json = args->json,
                     .by_system = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                             .object = args->object, .name = args->name),
                     .paths = &folders);
    const unsigned int retained = (folders.count < BOX_MORE) ? folders.count : BOX_MORE;
    for (unsigned int at = 0u; at < retained; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = folders.cell,
                                                                     .offset = (embed_word)at * PATH_MAX_LEN,
                                                                     .dst = args->rows[at],
                                                                     .bytes = PATH_MAX_LEN});
    }
    *args->row_count = retained;
    const int whole = folders.count <= BOX_MORE;
    toolchains_paths_release(&(ToolchainsPathsCfg){.paths = &folders});
    return whole;
}

// a string member of a manifest object copied into `out`, sized for `capacity`
EMBED_INLINE void start_string(const ServersStartCtx *args)
{
    const Json *json = args->json;
    unsigned int object = args->object;
    const char *name = args->name;
    unsigned long long size = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = object, .name = name),
                                        .length_pointer = &size);
    const unsigned long long copied_len = ((text != EMBED_NULL) && (size < args->capacity)) ? size : 0ULL;
    memor.cpy(
        &(MemoriaCfg){.dst = args->out, .src = (text != EMBED_NULL) ? text : "", .bytes = (embed_word)copied_len});
    args->out[copied_len] = '\0';
}

// a JSON member of a manifest object written into `out`, sized for `capacity`, empty where it has none
EMBED_INLINE void start_json(const ServersStartCtx *args)
{
    const Json *json = args->json;
    unsigned int object = args->object;
    const char *name = args->name;
    char *out = args->out;
    const unsigned int member =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json, .object = object, .name = name);
    VerbaLinea line = {out, args->capacity, 0ULL};
    if (member != JSON_NONE)
    {
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = member, .out = &line,
                   .indent = 0u, .sorted = 0);
    }
    if (!mmgr_line_ok(&line))
    {
        line.at = 0ULL;
    }
    (void)mmgr_line_finish(&line);
}

// a server's spec read from the manifest's tool at `tool`
EMBED_INLINE void start_spec(const ServersStartCtx *args)
{
    const Json *json = args->json;
    memor.set(&(MemoriaCfg){.dst = args->spec, .val = 0, .bytes = EMBED_SIZEOF(*args->spec)});
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->tool_u32, .name = "id",
               .out = args->spec->tool, .capacity = EMBED_SIZEOF(args->spec->tool));
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->tool_u32, .name = "name",
               .out = args->spec->name, .capacity = EMBED_SIZEOF(args->spec->name));
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->server, .name = "program",
               .out = args->spec->program, .capacity = EMBED_SIZEOF(args->spec->program));
    const unsigned int arguments = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = args->server, .name = "args");
    for (unsigned int at = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                      .node = arguments, .type = CFG_JSON_ARRAY)
                               ? json->node[arguments].first
                               : JSON_NONE;
         (at != JSON_NONE) && (args->spec->args < SERVERS_ARGS); at = json->node[at].next)
    {
        unsigned long long size = 0ULL;
        const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = at, .length_pointer = &size);
        if ((text != EMBED_NULL) && (size < EMBED_SIZEOF(args->spec->arg[0])))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->spec->arg[args->spec->args], .src = text, .bytes = (embed_word)size});
            args->spec->arg[args->spec->args][size] = '\0';
            args->spec->args += 1u;
        }
    }
    const unsigned int languages = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = args->server, .name = "languages");
    // the call reads a spec only for the tool whose array of languages names the one asked for. Thus the list is an
    // array
    for (unsigned int at = /* GCOVR_EXCL_BR_WITHOUT_HIT: 1/4 */ EMBED_CALL(json_tree_node_type.json_is,
                                                                           JsonTreeNodeTypeCfg, .json_read = json,
                                                                           .node = languages, .type = CFG_JSON_ARRAY)
                               ? json->node[languages].first
                               : JSON_NONE;
         (at != JSON_NONE) && (args->spec->languages < SERVERS_LANGUAGES); at = json->node[at].next)
    {
        unsigned long long size = 0ULL;
        const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = at, .length_pointer = &size);
        if ((text != EMBED_NULL) && (size < NAME_MAX_LEN))
        {
            memor.cpy(&(MemoriaCfg){
                .dst = args->spec->language[args->spec->languages], .src = text, .bytes = (embed_word)size});
            args->spec->language[args->spec->languages][size] = '\0';
            args->spec->languages += 1u;
        }
    }
    const unsigned int ids = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                        .object = args->server, .name = "ids");
    for (unsigned int at = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = ids,
                                      .type = CFG_JSON_OBJECT)
                               ? json->node[ids].first
                               : JSON_NONE;
         (at != JSON_NONE) && (args->spec->ids < SERVERS_LANGUAGES); at = json->node[at].next)
    {
        unsigned long long size = 0ULL;
        const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = at, .length_pointer = &size);
        const char *const key = json->text + json->node[at].key;
        if ((text != EMBED_NULL) && (size < NAME_MAX_LEN) &&
            (cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}) < EMBED_SIZEOF(args->spec->id_extension[0])))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->spec->id_extension[args->spec->ids],
                                    .src = key,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}) + 1u});
            memor.cpy(
                &(MemoriaCfg){.dst = args->spec->id_name[args->spec->ids], .src = text, .bytes = (embed_word)size});
            args->spec->id_name[args->spec->ids][size] = '\0';
            args->spec->ids += 1u;
        }
    }
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->server, .name = "setup",
               .out = args->spec->setup, .capacity = EMBED_SIZEOF(args->spec->setup));
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->server, .name = "projects",
               .out = args->spec->projects, .capacity = EMBED_SIZEOF(args->spec->projects));
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->server, .name = "checks",
               .out = args->spec->checks, .capacity = EMBED_SIZEOF(args->spec->checks));
    EMBED_CALL(start_json, ServersStartCtx, .json = json, .object = args->server, .name = "blocked",
               .out = args->spec->blocked_args, .capacity = EMBED_SIZEOF(args->spec->blocked_args));
    EMBED_CALL(start_json, ServersStartCtx, .json = json, .object = args->server, .name = "trusted",
               .out = args->spec->trusted, .capacity = EMBED_SIZEOF(args->spec->trusted));
    args->spec->slices = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                    .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                       .json_read = json, .object = args->server, .name = "slices"),
                                    .type = CFG_JSON_TRUE);
    const unsigned int box = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                        .object = args->server, .name = "box");
    const int reads_whole = EMBED_CALL(start_box_list, ServersStartCtx, .json = json, .object = box, .name = "reads",
                                       .rows = args->spec->box_read, .row_count = &args->spec->box_reads);
    const int writes_whole = EMBED_CALL(start_box_list, ServersStartCtx, .json = json, .object = box, .name = "writes",
                                        .rows = args->spec->box_write, .row_count = &args->spec->box_writes);
    const int runs_whole = EMBED_CALL(start_box_list, ServersStartCtx, .json = json, .object = box, .name = "runs",
                                      .rows = args->spec->box_run, .row_count = &args->spec->box_runs);
    args->spec->box_whole = reads_whole && writes_whole && runs_whole;
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = box, .name = "build_setting",
               .out = args->spec->build_setting, .capacity = EMBED_SIZEOF(args->spec->build_setting));
}

int servers_spec_for(const ServersLanguageCtx *args)
{
    Json manifest_json;
    const unsigned int manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                             .json_out = &manifest_json, .nodes_more = 0u, .text_more = 0ULL);
    int found = 0;
    for (unsigned int tool = (manifest != JSON_NONE) ? manifest_json.node[manifest].first : JSON_NONE;
         !found && (tool != JSON_NONE); tool = manifest_json.node[tool].next)
    {
        const unsigned int server = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                               .json_read = &manifest_json, .object = tool, .name = "server");
        const unsigned int languages = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                  .json_read = &manifest_json, .object = server, .name = "languages");
        for (unsigned int at = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &manifest_json,
                                          .node = languages, .type = CFG_JSON_ARRAY)
                                   ? manifest_json.node[languages].first
                                   : JSON_NONE;
             !found && (at != JSON_NONE); at = manifest_json.node[at].next)
        {
            unsigned long long size = 0ULL;
            const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                .json_read = &manifest_json, .node = at, .length_pointer = &size);
            found = (text != EMBED_NULL) &&
                    (cellul.len(&(CatenaFinitaCfg){.src = args->language, .cap = POOL_BYTES}) == size) &&
                    (memor.cmp(&(MemoriaCfg){.src = text, .other = args->language, .bytes = (embed_word)size}) == 0);
        }
        if (found)
        {
            EMBED_CALL(start_spec, ServersStartCtx, .json = &manifest_json, .tool_u32 = tool, .server = server,
                       .spec = args->spec);
        }
    }
    g_platform_guard->buf_release(manifest_json.node, mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&manifest_json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return found;
}

// a file that a server had open, kept for the one started after it
void servers_start_reopen_store(const EachPathTextLengthCfg *args)
{
    const char *text = args->text;
    // Explicit cast reads the context as the files of the start
    Keyed *const reopen = (Keyed *)args->context;
    (void)EMBED_CALL(keyed_key_adjacent.put, KeyedKeyAdjacentCfg, .keyed_out = reopen, .key = args->path,
                     .adjacent_value = "", .text = text, .size_value = args->length);
}

// an entry of a folder the search reads: a folder gone into, no deeper than the search goes, or a project
static void launch_project_entry(const EachNameIsFolderCfg *args)
{
    void *context = args->context;
    CliServersProjects *const projects = context;
    static const char *const s_not[4] = {"target", "build", "node_modules", "archive"};
    char path[PATH_MAX_LEN];
    if (args->is_folder)
    {
        int skipped = (args->name[0] == '.') || (projects->at_depth >= CLI_SERVERS_PROJECT_DEPTH);
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            skipped =
                skipped || cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_not[at], .cap = POOL_BYTES});
        }
        if (!skipped)
        {
            EMBED_CALL(root_internal.full, JupyterRootCtx, .root = projects->at, .relative = args->name,
                       .joined = path);
            const char *const above = projects->at;
            projects->at = path;
            projects->at_depth += 1u;
            (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = path,
                             .each = launch_project_entry, .context_bytess = projects);
            projects->at = above;
            projects->at_depth -= 1u;
        }
        return;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = projects->name, .cap = POOL_BYTES}))
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = projects->at, .relative = args->name, .joined = path);
        mmgr_line_put_n(&projects->found.line, path,
                        cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u);
        projects->count += 1u;
    }
}

void servers_projects_in(const ServersRootOutCtx *args)
{
    CliServersProjects projects = {args->name, args->root, 0u, {EMBED_NULL}, 0u};
    platform_text_begun(&projects.found, CLI_SERVERS_FOUND_CAPACITY, platform_place_g_servers_launch_owner,
                        PLATFORM_TIER_TEMPORARY);
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->root,
                     .each = launch_project_entry, .context_bytess = &projects);
    // the projects in order, each by where it starts among those found
    const unsigned int count = mmgr_line_ok(&projects.found.line) ? projects.count : 0u;
    const char **const found =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(count * EMBED_SIZEOF(*found), g_servers_launch_owner)
                      : EMBED_NULL;
    const unsigned int list_entries = (found != EMBED_NULL) ? count : 0u;
    const char *path = projects.found.cell;
    for (unsigned int at = 0u; at < list_entries; at += 1u)
    {
        found[at] = path;
        path += cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u;
    }
    for (unsigned int at = 1u; at < list_entries; at += 1u)
    {
        const char *const swap = found[at];
        unsigned int place = at;
        while ((place > 0u) &&
               (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = found[place - 1u], .other_pointer = swap) > 0))
        {
            found[place] = found[place - 1u];
            place -= 1u;
        }
        found[place] = swap;
    }
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u; at < list_entries; at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? "," : "");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)found[at],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = found[at], .cap = POOL_BYTES}));
    }
    mmgr_line_ch(args->out, ']');
    g_platform_guard->buf_release(found, g_servers_launch_owner);
    platform_text_ended(&projects.found);
}
