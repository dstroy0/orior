// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_start.c: a server found and started. The toolchain whose `server` serves a language gives it. The call starts
// the server of a tree where it does not run, at the tree's top. It stops every server where the servers serve another
// tree.
//
// The call starts clangd again where the build's database changed, and gives it back its files. It starts again a
// server that ended, and gives it back its files. Where it ended RESTARTS times of late, the call leaves it stopped,
// and reports why. It does not try again a server that it cannot find or that does not start, until the tree changes.
//
// The call gives a server that checks its projects as a whole each project that the tree contains. It adds to its own
// options the options of a tree whose own code is off, or whose code runs.
#include "../builds/compile_db.h"
#include "../command_line/callback_cfg.h"
#include "../machine/overseer.h"
#include "../toolchains/toolchains.h"
#include "servers_internal.h"

#include "../text/text.h"

CliServersState g_cli_servers = {0};

// the files that a server had open when it ended or started again, for the one started after it
static CliKeyed s_reopen;

// the manifest read, under its own lock

typedef struct
{
    const CliJson *json;
    unsigned int object;
    const char *name;
    char *out;
    unsigned long long capacity;
    unsigned int tool_u32;
    unsigned int server;
    CliServerSpec *spec;
    const char *tool;
    const char *err_msg;
    char (*rows)[CLI_PATH_MAX_LEN];
    unsigned int *row_count;
} ServersStartCtx;

// The folders of the list `name` of the box at `object`, a map by system, copied into `rows`, their count into
// `row_count`. 1, or 0 where the list names more than CLI_BOX_MORE
EMBED_INLINE int start_box_list(const ServersStartCtx *args)
{
    CliToolchainsPaths folders = {NULL, 0u, 0u};
    (void)EMBED_CALL(cli_toolchains_json_count.folders_for, CliToolchainsJsonCountCfg, .json = args->json,
                     .by_system = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                             .json_read = args->json, .object = args->object, .name = args->name),
                     .paths = &folders);
    const unsigned int kept = (folders.count < CLI_BOX_MORE) ? folders.count : CLI_BOX_MORE;
    for (unsigned int at = 0u; at < kept; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = folders.cell,
                                                                     .offset = (embed_word)at * CLI_PATH_MAX_LEN,
                                                                     .dst = args->rows[at],
                                                                     .bytes = CLI_PATH_MAX_LEN});
    }
    *args->row_count = kept;
    const int whole = folders.count <= CLI_BOX_MORE;
    cli_toolchains_paths_release(&(CliToolchainsPathsCfg){.paths = &folders});
    return whole;
}
// a string member of a manifest object copied into `out`, sized for `capacity`
EMBED_INLINE void start_string(const ServersStartCtx *args)
{
    const CliJson *json = args->json;
    unsigned int object = args->object;
    const char *name = args->name;
    unsigned long long size = 0ULL;
    const char *const text =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                      .object = object, .name = name),
                   .length_pointer = &size);
    const unsigned long long copied_len = ((text != NULL) && (size < args->capacity)) ? size : 0ULL;
    memor.cpy(&(MemoriaCfg){.dst = args->out, .src = (text != NULL) ? text : "", .bytes = (embed_word)copied_len});
    args->out[copied_len] = '\0';
}

// a JSON member of a manifest object written into `out`, sized for `capacity`, empty where it has none
EMBED_INLINE void start_json(const ServersStartCtx *args)
{
    const CliJson *json = args->json;
    unsigned int object = args->object;
    const char *name = args->name;
    char *out = args->out;
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = object, .name = name);
    VerbaLinea line = {out, args->capacity, 0ULL};
    if (member != CLI_JSON_NONE)
    {
        EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = json, .node = member,
                   .out = &line, .indent = 0u, .sorted = 0);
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
    const CliJson *json = args->json;
    memor.set(&(MemoriaCfg){.dst = args->spec, .val = 0, .bytes = sizeof(*args->spec)});
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->tool_u32, .name = "id",
               .out = args->spec->tool, .capacity = sizeof(args->spec->tool));
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->tool_u32, .name = "name",
               .out = args->spec->name, .capacity = sizeof(args->spec->name));
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->server, .name = "program",
               .out = args->spec->program, .capacity = sizeof(args->spec->program));
    const unsigned int arguments = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                              .object = args->server, .name = "args");
    for (unsigned int at = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                      .node = arguments, .type = CFG_JSON_ARRAY)
                               ? json->node[arguments].first
                               : CLI_JSON_NONE;
         (at != CLI_JSON_NONE) && (args->spec->args < CLI_SERVERS_ARGS); at = json->node[at].next)
    {
        unsigned long long size = 0ULL;
        const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                            .json_read = json, .node = at, .length_pointer = &size);
        if ((text != NULL) && (size < sizeof(args->spec->arg[0])))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->spec->arg[args->spec->args], .src = text, .bytes = (embed_word)size});
            args->spec->arg[args->spec->args][size] = '\0';
            args->spec->args += 1u;
        }
    }
    const unsigned int languages = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                              .object = args->server, .name = "languages");
    for (unsigned int at = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                      .node = languages, .type = CFG_JSON_ARRAY)
                               ? json->node[languages].first
                               : CLI_JSON_NONE;
         (at != CLI_JSON_NONE) && (args->spec->languages < CLI_SERVERS_LANGUAGES); at = json->node[at].next)
    {
        unsigned long long size = 0ULL;
        const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                            .json_read = json, .node = at, .length_pointer = &size);
        if ((text != NULL) && (size < CLI_NAME_MAX_LEN))
        {
            memor.cpy(&(MemoriaCfg){
                .dst = args->spec->language[args->spec->languages], .src = text, .bytes = (embed_word)size});
            args->spec->language[args->spec->languages][size] = '\0';
            args->spec->languages += 1u;
        }
    }
    const unsigned int ids = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                        .object = args->server, .name = "ids");
    for (unsigned int at = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                      .node = ids, .type = CFG_JSON_OBJECT)
                               ? json->node[ids].first
                               : CLI_JSON_NONE;
         (at != CLI_JSON_NONE) && (args->spec->ids < CLI_SERVERS_LANGUAGES); at = json->node[at].next)
    {
        unsigned long long size = 0ULL;
        const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                            .json_read = json, .node = at, .length_pointer = &size);
        const char *const key = json->text + json->node[at].key;
        if ((text != NULL) && (size < CLI_NAME_MAX_LEN) &&
            (cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_POOL_BYTES}) < sizeof(args->spec->id_extension[0])))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->spec->id_extension[args->spec->ids],
                                    .src = key,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = CLI_POOL_BYTES}) + 1u});
            memor.cpy(
                &(MemoriaCfg){.dst = args->spec->id_name[args->spec->ids], .src = text, .bytes = (embed_word)size});
            args->spec->id_name[args->spec->ids][size] = '\0';
            args->spec->ids += 1u;
        }
    }
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->server, .name = "setup",
               .out = args->spec->setup, .capacity = sizeof(args->spec->setup));
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->server, .name = "projects",
               .out = args->spec->projects, .capacity = sizeof(args->spec->projects));
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->server, .name = "checks",
               .out = args->spec->checks, .capacity = sizeof(args->spec->checks));
    EMBED_CALL(start_json, ServersStartCtx, .json = json, .object = args->server, .name = "blocked",
               .out = args->spec->blocked_args, .capacity = sizeof(args->spec->blocked_args));
    EMBED_CALL(start_json, ServersStartCtx, .json = json, .object = args->server, .name = "trusted",
               .out = args->spec->trusted, .capacity = sizeof(args->spec->trusted));
    args->spec->slices = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                    .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                       .json_read = json, .object = args->server, .name = "slices"),
                                    .type = CFG_JSON_TRUE);
    const unsigned int box = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                        .object = args->server, .name = "box");
    const int reads_whole = EMBED_CALL(start_box_list, ServersStartCtx, .json = json, .object = box, .name = "reads",
                                       .rows = args->spec->box_read, .row_count = &args->spec->box_reads);
    const int writes_whole = EMBED_CALL(start_box_list, ServersStartCtx, .json = json, .object = box, .name = "writes",
                                        .rows = args->spec->box_write, .row_count = &args->spec->box_writes);
    const int runs_whole = EMBED_CALL(start_box_list, ServersStartCtx, .json = json, .object = box, .name = "runs",
                                      .rows = args->spec->box_run, .row_count = &args->spec->box_runs);
    args->spec->box_whole = reads_whole && writes_whole && runs_whole;
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = box, .name = "build_setting",
               .out = args->spec->build_setting, .capacity = sizeof(args->spec->build_setting));
}

int cli_servers_spec_for(const CliServersLanguageCtx *args)
{
    CliJson manifest_json;
    const unsigned int manifest = EMBED_CALL(cli_toolchains_json_nodes_more.manifest, CliToolchainsJsonNodesMoreCfg,
                                             .json_out = &manifest_json, .nodes_more = 0u, .text_more = 0ULL);
    int found = 0;
    for (unsigned int tool = (manifest != CLI_JSON_NONE) ? manifest_json.node[manifest].first : CLI_JSON_NONE;
         !found && (tool != CLI_JSON_NONE); tool = manifest_json.node[tool].next)
    {
        const unsigned int server = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                               .json_read = &manifest_json, .object = tool, .name = "server");
        const unsigned int languages = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                  .json_read = &manifest_json, .object = server, .name = "languages");
        for (unsigned int at = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                          .json_read = &manifest_json, .node = languages, .type = CFG_JSON_ARRAY)
                                   ? manifest_json.node[languages].first
                                   : CLI_JSON_NONE;
             !found && (at != CLI_JSON_NONE); at = manifest_json.node[at].next)
        {
            unsigned long long size = 0ULL;
            const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                                .json_read = &manifest_json, .node = at, .length_pointer = &size);
            found = (text != NULL) &&
                    (cellul.len(&(CatenaFinitaCfg){.src = args->language, .cap = CLI_POOL_BYTES}) == size) &&
                    (memor.cmp(&(MemoriaCfg){.src = text, .other = args->language, .bytes = (embed_word)size}) == 0);
        }
        if (found)
        {
            EMBED_CALL(start_spec, ServersStartCtx, .json = &manifest_json, .tool_u32 = tool, .server = server,
                       .spec = args->spec);
        }
    }
    g_platform_guard->persistent_buf_release(manifest_json.node,
                                             mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&manifest_json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return found;
}

void cli_servers_id_get(const CliServersPathLanguageCtx *args)
{
    const char *const dot = EMBED_CALL(
        cli_text_byte.last, CliTextByteCfg, .text = args->path,
        .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}), .byte = '.');
    const char *const slash = EMBED_CALL(
        cli_text_byte.last, CliTextByteCfg, .text = args->path,
        .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}), .byte = '/');
    const char *const back = EMBED_CALL(
        cli_text_byte.last, CliTextByteCfg, .text = args->path,
        .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}), .byte = '\\');
    const int named = (dot != NULL) && ((slash == NULL) || (dot > slash)) && ((back == NULL) || (dot > back));
    char extension[32] = {0};
    if (named)
    {
        (void)EMBED_CALL(cli_text_out_capacity.lowered_into, CliTextOutCapacityCfg, .out_capacity = extension,
                         .capacity = sizeof(extension), .text = dot + 1);
    }
    VerbaLinea line = {args->id_out, CLI_NAME_MAX_LEN, 0ULL};
    for (unsigned int at = 0u; at < args->spec_read->ids; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){
                .src = args->spec_read->id_extension[at], .other = extension, .cap = CLI_POOL_BYTES}))
        {
            mmgr_line_put(&line, args->spec_read->id_name[at]);
            (void)mmgr_line_finish(&line);
            return;
        }
    }
    mmgr_line_put(&line, args->language);
    (void)mmgr_line_finish(&line);
}

CliLsp *cli_servers_owner_get(const CliServersPathLspCtx *args)
{
    const char *path = args->path;
    CliLsp *found = NULL;
    unsigned int at = 0u;
    while ((found == NULL) && (at < CLI_SERVERS_MAX))
    {
        CliServerRunning *const one = &g_cli_servers.running[at];
        if (one->used && EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = one->lsp, .path = path))
        {
            found = one->lsp;
            EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = found);
        }
        at += 1u;
    }
    return found;
}

int cli_servers_slicing(const CliServersCtx *args)
{
    int slicing = 0;
    for (unsigned int at = 0u; at < CLI_SERVERS_MAX; at += 1u)
    {
        const CliServerRunning *const one = &g_cli_servers.running[at];
        slicing |= one->used && (one->lsp == args->server_read) && one->spec.slices;
    }
    return slicing;
}

// a file that a server had open, kept for the one started after it
static void start_reopen_store(const CliEachPathTextLengthCfg *args)
{
    const char *text = args->text;
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = &s_reopen, .key = args->path,
                     .adjacent_value = "", .text = text, .size_value = args->length);
}

// the running server of `tool`: its place, CLI_SERVERS_MAX where none runs
EMBED_INLINE unsigned int start_running(const ServersStartCtx *args)
{
    for (unsigned int at = 0u; at < CLI_SERVERS_MAX; at += 1u)
    {
        if (g_cli_servers.running[at].used &&
            (cellul.eq(&(CatenaFinitaCfg){
                .src = g_cli_servers.running[at].spec.tool, .other = args->tool, .cap = CLI_POOL_BYTES})))
        {
            return at;
        }
    }
    return CLI_SERVERS_MAX;
}

// why the toolchain `tool` failed, NULL where it did not
EMBED_INLINE const char *start_fail(const ServersStartCtx *args)
{
    for (unsigned int at = 0u; at < g_cli_servers.failed; at += 1u)
    {
        if (cellul.eq(
                &(CatenaFinitaCfg){.src = g_cli_servers.failed_tool[at], .other = args->tool, .cap = CLI_POOL_BYTES}))
        {
            return g_cli_servers.failed_msg[at];
        }
    }
    return NULL;
}

// why the toolchain `tool` failed recorded
EMBED_INLINE void start_failure(const ServersStartCtx *args)
{
    unsigned int at = 0u;
    while ((at < g_cli_servers.failed) &&
           (!cellul.eq(
               &(CatenaFinitaCfg){.src = g_cli_servers.failed_tool[at], .other = args->tool, .cap = CLI_POOL_BYTES})))
    {
        at += 1u;
    }
    if (at == CLI_SERVERS_FAILED)
    {
        return;
    }
    g_cli_servers.failed += (at == g_cli_servers.failed) ? 1u : 0u;
    VerbaLinea line = {g_cli_servers.failed_tool[at], CLI_NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->tool);
    (void)mmgr_line_finish(&line);
    VerbaLinea why = {g_cli_servers.failed_msg[at], sizeof(g_cli_servers.failed_msg[at]), 0ULL};
    mmgr_line_put(&why, args->err_msg);
    (void)mmgr_line_finish(&why);
}

// whether the call may start again the server of the toolchain `tool`, which ended. The call counts its end
EMBED_INLINE int start_again(const ServersStartCtx *args)
{
    unsigned int at = 0u;
    while ((at < g_cli_servers.restarted) &&
           (!cellul.eq(
               &(CatenaFinitaCfg){.src = g_cli_servers.restart_tool[at], .other = args->tool, .cap = CLI_POOL_BYTES})))
    {
        at += 1u;
    }
    if (at == CLI_SERVERS_FAILED)
    {
        return 1;
    }
    if (at == g_cli_servers.restarted)
    {
        VerbaLinea line = {g_cli_servers.restart_tool[at], CLI_NAME_MAX_LEN, 0ULL};
        mmgr_line_put(&line, args->tool);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(cli_container_restarts.restarts_init, CliContainerRestartsCfg,
                   .restarts = &g_cli_servers.restarts[at], .max = CLI_SERVERS_RESTARTS,
                   .within = CLI_SERVERS_RESTARTS_WITHIN);
        g_cli_servers.restarted += 1u;
    }
    return EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg,
                      .restarts = &g_cli_servers.restarts[at], .at = cli_clock_milliseconds());
}

CliLsp *cli_servers_server(const CliServersLanguageCtx *args)
{
    const char *root = args->root;
    CliServerSpec *spec = args->spec;
    VerbaLinea *err_msg = args->err_msg;
    if (!EMBED_CALL(cli_servers_language_internal.spec_for, CliServersLanguageCtx, .language = args->language,
                    .spec = spec))
    {
        return NULL;
    }
    if (!cellul.eq(&(CatenaFinitaCfg){.src = g_cli_servers.root, .other = root, .cap = CLI_POOL_BYTES}))
    {
        cli_servers_stop_all();
        VerbaLinea line = {g_cli_servers.root, CLI_PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, root);
        (void)mmgr_line_finish(&line);
    }
    EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &s_reopen);
    EMBED_CALL(cli_keyed_name.begin, CliKeyedNameCfg, .keyed_out = &s_reopen, .name = "files to open again",
               .entries_max = 256u);
    const unsigned int at = EMBED_CALL(start_running, ServersStartCtx, .tool = spec->tool);
    static CliDatabase s_database;
    if ((at < CLI_SERVERS_MAX) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = spec->program, .other = "clangd", .cap = CLI_POOL_BYTES})) &&
        EMBED_CALL(cli_lsp_context.alive, CliLspContextCfg, .lsp = g_cli_servers.running[at].lsp) &&
        EMBED_CALL(cli_compile_db_root_database.refresh, CliCompileDbRootDatabaseCfg, .root = root,
                   .database = &s_database))
    {
        CliLsp *const old = g_cli_servers.running[at].lsp;
        g_cli_servers.running[at].used = 0;
        EMBED_CALL(cli_lsp_context.open_each, CliLspContextCfg, .lsp = old, .each = start_reopen_store,
                   .context = NULL);
        EMBED_CALL(cli_servers_path_lsp_internal.stop_later, CliServersPathLspCtx, .lsp = old);
    }
    else if (at < CLI_SERVERS_MAX)
    {
        CliLsp *const server = g_cli_servers.running[at].lsp;
        if (EMBED_CALL(cli_lsp_context.alive, CliLspContextCfg, .lsp = server))
        {
            EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = server);
            return server;
        }
        g_cli_servers.running[at].used = 0;
        if (!EMBED_CALL(start_again, ServersStartCtx, .tool = spec->tool))
        {
            char why[CLI_LSP_COMPLAINT];
            VerbaLinea complaint = {why, sizeof(why), 0ULL};
            EMBED_CALL(cli_lsp_path_out.complaint, CliLspPathOutCfg, .lsp = server, .out = &complaint);
            mmgr_line_put(err_msg, spec->program);
            mmgr_line_put(err_msg, " ended ");
            mmgr_line_decimal(err_msg, CLI_SERVERS_RESTARTS + 1u, 1u);
            mmgr_line_put(err_msg, " times within ");
            mmgr_line_decimal(err_msg, CLI_SERVERS_RESTARTS_WITHIN / 1000u, 1u);
            mmgr_line_put(err_msg, " s and is left stopped");
            if (complaint.at > 0u)
            {
                mmgr_line_put(err_msg, ": ");
                mmgr_line_put_n(err_msg, why, complaint.at);
            }
            (void)mmgr_line_finish(err_msg);
            EMBED_CALL(start_failure, ServersStartCtx, .tool = spec->tool, .err_msg = err_msg->out);
            EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
            // the server stays stopped, and its dot shows the failure
            EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = spec->tool, .role = CLI_OVERSEER_SERVER,
                       .event = CLI_OVERSEER_FAILED);
            return NULL;
        }
        EMBED_CALL(cli_lsp_context.open_each, CliLspContextCfg, .lsp = server, .each = start_reopen_store,
                   .context = NULL);
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
    }
    const char *const failed = EMBED_CALL(start_fail, ServersStartCtx, .tool = spec->tool);
    if (failed != NULL)
    {
        mmgr_line_put(err_msg, failed);
        return NULL;
    }
    CliLsp *const server = EMBED_CALL(cli_servers_root_internal.launch, CliServersRootCtx, .root = root,
                                      .spec_read = spec, .sink = args->sink, .err_msg = err_msg);
    if (server == NULL)
    {
        (void)mmgr_line_finish(err_msg);
        EMBED_CALL(start_failure, ServersStartCtx, .tool = spec->tool, .err_msg = err_msg->out);
        return NULL;
    }
    for (unsigned int one = 0u; one < s_reopen.entries; one += 1u)
    {
        CliKeyedEntry entry = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_reopen.page[one / CLI_KEYED_PAGE],
                                .offset = (embed_word)(one % CLI_KEYED_PAGE) * sizeof(entry),
                                .dst = &entry,
                                .bytes = sizeof(entry)});
        if (!entry.used)
        {
            continue;
        }
        // the path is the key, read out of the entry's cell; the text goes to the server out of the cell
        char path[CLI_PATH_MAX_LEN];
        const unsigned long long path_bytes = (entry.key_size < sizeof(path)) ? entry.key_size : (sizeof(path) - 1u);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = entry.cell, .offset = 0u, .dst = path, .bytes = (embed_word)path_bytes});
        path[path_bytes] = '\0';
        char id[CLI_NAME_MAX_LEN];
        EMBED_CALL(cli_servers_path_language_internal.id_get, CliServersPathLanguageCtx, .spec_read = spec,
                   .path = path, .language = args->language, .id_out = id);
        char ignored[256];
        VerbaLinea quiet = {ignored, sizeof(ignored), 0ULL};
        (void)EMBED_CALL(cli_lsp_err_msg_text.open, CliLspErrMsgTextCfg, .lsp = server, .path = path, .language_id = id,
                         .cell = entry.cell, .at = entry.text_at, .length = entry.text_size, .err_msg = &quiet);
    }
    for (unsigned int index = 0u; index < CLI_SERVERS_MAX; index += 1u)
    {
        if (!g_cli_servers.running[index].used)
        {
            g_cli_servers.running[index].used = 1;
            g_cli_servers.running[index].lsp = server;
            g_cli_servers.running[index].spec = *spec;
            g_cli_servers.running[index].waits = 0u;
            g_cli_servers.running[index].pending_requests = 0ULL;
            g_cli_servers.running[index].quiet_from = cli_clock_milliseconds();
            break;
        }
    }
    EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = server);
    return server;
}
