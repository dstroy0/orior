// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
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
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../machine/overseer.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "../../../../includes/servers/servers_internal.h"

#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"

CliServersState g_cli_servers = {0};

// The jobs of the servers' table, one at a time, on a claim and job ring of their own. The wake moves as a launch
// puts its server in its place or gives its place back
static CliJobRing s_table_jobs = CLI_JOB_RING_INIT(s_table_jobs);
static CliWake s_placed = CLI_WAKE_INIT;

void cli_servers_table_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_table_jobs, run, context);
}

// the tree and the sink of the servers copied out, as a job of the servers' table
static void start_tree_job(void *context)
{
    // Explicit cast reads the context as the copy
    CliServersTree *const tree = (CliServersTree *)context;
    memor.cpy(&(MemoriaCfg){.dst = tree->root, .src = g_cli_servers.root, .bytes = CLI_PATH_MAX_LEN});
    memor.cpy(&(MemoriaCfg){.dst = tree->checked_root, .src = g_cli_servers.checked_root, .bytes = CLI_PATH_MAX_LEN});
    tree->sink = g_cli_servers.sink;
    tree->has_sink = g_cli_servers.has_sink;
}

void cli_servers_tree_read(CliServersTree *tree)
{
    cli_servers_table_run(start_tree_job, tree);
}

// the tree checked and the sink of a file that opens written, as a job of the servers' table
static void start_checked_job(void *context)
{
    // Explicit cast reads the context as the tree and the sink to write
    const CliServersTree *const tree = (const CliServersTree *)context;
    g_cli_servers.sink = tree->sink;
    g_cli_servers.has_sink = 1;
    VerbaLinea checked = {g_cli_servers.checked_root, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&checked, tree->checked_root);
    (void)mmgr_line_finish(&checked);
}

void cli_servers_tree_checked(const char *checked_root, const CliServersSink *sink)
{
    // the checkers named read again as a file opens in another tree
    CliServersTree before;
    cli_servers_tree_read(&before);
    if (!cellul.eq(&(CatenaFinitaCfg){.src = before.checked_root, .other = checked_root, .cap = CLI_POOL_BYTES}))
    {
        cli_servers_checkers_named();
    }
    CliServersTree tree;
    memor.set(&(MemoriaCfg){.dst = &tree, .val = 0, .bytes = sizeof(tree)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = tree.checked_root, .src = checked_root, .cap = CLI_PATH_MAX_LEN});
    tree.sink = *sink;
    cli_servers_table_run(start_checked_job, &tree);
}

// The compile database that the refresh of clangd compares with, read and written in jobs of a ring of its own
static CliDatabase s_database;
static CliJobRing s_database_jobs = CLI_JOB_RING_INIT(s_database_jobs);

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
    const unsigned int retained = (folders.count < CLI_BOX_MORE) ? folders.count : CLI_BOX_MORE;
    for (unsigned int at = 0u; at < retained; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = folders.cell,
                                                                     .offset = (embed_word)at * CLI_PATH_MAX_LEN,
                                                                     .dst = args->rows[at],
                                                                     .bytes = CLI_PATH_MAX_LEN});
    }
    *args->row_count = retained;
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
    // the call reads a spec only for the tool whose array of languages names the one asked for. Thus the list is an
    // array
    for (unsigned int at = /* GCOVR_EXCL_BR_WITHOUT_HIT: 1/4 */ EMBED_CALL(cli_json_tree_node_type.json_is,
                                                                           CliJsonTreeNodeTypeCfg, .json_read = json,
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
    g_platform_guard->buf_release(manifest_json.node, mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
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

static CliLsp *cli_servers_owner_get_run(const CliServersPathLspCtx *args)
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

// One call of cli_servers_owner_get as a job of the servers_table: its arguments, and its result as the job ends
typedef struct
{
    const CliServersPathLspCtx *args;
    CliLsp *result;
} CliServersTableJobServersOwnerGet;

// the job of cli_servers_owner_get, run by the thread that holds the claim of the servers_table
static void cli_servers_owner_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliServersTableJobServersOwnerGet *const call = (CliServersTableJobServersOwnerGet *)context;
    call->result = cli_servers_owner_get_run(call->args);
}

CliLsp *cli_servers_owner_get(const CliServersPathLspCtx *args)
{
    CliServersTableJobServersOwnerGet call = {args, 0};
    cli_servers_table_run(cli_servers_owner_get_job, &call);
    return call.result;
}

static int cli_servers_slicing_run(const CliServersCtx *args)
{
    int slicing = 0;
    for (unsigned int at = 0u; at < CLI_SERVERS_MAX; at += 1u)
    {
        const CliServerRunning *const one = &g_cli_servers.running[at];
        slicing |= one->used && (one->lsp == args->server_read) && one->spec.slices;
    }
    return slicing;
}

// One call of cli_servers_slicing as a job of the servers_table: its arguments, and its result as the job ends
typedef struct
{
    const CliServersCtx *args;
    int result;
} CliServersTableJobServersSlicing;

// the job of cli_servers_slicing, run by the thread that holds the claim of the servers_table
static void cli_servers_slicing_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliServersTableJobServersSlicing *const call = (CliServersTableJobServersSlicing *)context;
    call->result = cli_servers_slicing_run(call->args);
}

int cli_servers_slicing(const CliServersCtx *args)
{
    CliServersTableJobServersSlicing call = {args, 0};
    cli_servers_table_run(cli_servers_slicing_job, &call);
    return call.result;
}

// a file that a server had open, kept for the one started after it
static void start_reopen_store(const CliEachPathTextLengthCfg *args)
{
    const char *text = args->text;
    // Explicit cast reads the context as the files of the start
    CliKeyed *const reopen = (CliKeyed *)args->context;
    (void)EMBED_CALL(cli_keyed_key_adjacent.put, CliKeyedKeyAdjacentCfg, .keyed_out = reopen, .key = args->path,
                     .adjacent_value = "", .text = text, .size_value = args->length);
}

// the place of `tool`'s server, one that runs or one that a launch holds: its place, CLI_SERVERS_MAX where it has
// none. The call runs in a job of the servers' table
EMBED_INLINE unsigned int start_running(const ServersStartCtx *args)
{
    for (unsigned int at = 0u; at < CLI_SERVERS_MAX; at += 1u)
    {
        if ((g_cli_servers.running[at].used || g_cli_servers.running[at].starting) &&
            (cellul.eq(&(CatenaFinitaCfg){
                .src = g_cli_servers.running[at].spec.tool, .other = args->tool, .cap = CLI_POOL_BYTES})))
        {
            return at;
        }
    }
    return CLI_SERVERS_MAX;
}

// why the toolchain `tool` failed, NULL where it did not. The call runs in a job of the servers' table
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

// why the toolchain `tool` failed recorded. The call runs in a job of the servers' table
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

// whether the call may start again the server of the toolchain `tool`, which ended. The call counts its end, in a
// job of the servers' table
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

// what a look at the place of a toolchain's server found
#define SERVERS_LOOK_RESERVED 0
#define SERVERS_LOOK_RUNNING 1
#define SERVERS_LOOK_STARTING 2
#define SERVERS_LOOK_FAILED 3

// One look at the place of a toolchain's server: the spec, the place and what it holds, the server referenced, and why
// the toolchain failed. Then, for a server to take out, whether it is clangd's to start afresh. Also whether the look
// took it out, and whether it may start again
typedef struct
{
    const CliServerSpec *spec;
    unsigned int at;
    int state;
    CliLsp *lsp;
    char failed[1024];
    int clangd;
    int retired;
    int again;
} ServersStartLook;

// the place of the toolchain's server looked at, as a job of the servers' table. A running server comes back
// referenced. A place that a launch holds sends the caller to wait. Else a failure comes back, or the look reserves a
// free place for the caller's launch, CLI_SERVERS_MAX where every place is in use
static void start_looked_job(void *context)
{
    // Explicit cast reads the context as the look
    ServersStartLook *const look = (ServersStartLook *)context;
    const char *const tool = look->spec->tool;
    look->at = EMBED_CALL(start_running, ServersStartCtx, .tool = tool);
    if (look->at < CLI_SERVERS_MAX)
    {
        CliServerRunning *const one = &g_cli_servers.running[look->at];
        look->state = one->starting ? SERVERS_LOOK_STARTING : SERVERS_LOOK_RUNNING;
        look->lsp = one->starting ? NULL : one->lsp;
        if (look->lsp != NULL)
        {
            EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = look->lsp);
        }
        return;
    }
    const char *const failed = EMBED_CALL(start_fail, ServersStartCtx, .tool = tool);
    if (failed != NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = look->failed, .src = failed, .cap = sizeof(look->failed)});
        look->state = SERVERS_LOOK_FAILED;
        return;
    }
    look->state = SERVERS_LOOK_RESERVED;
    for (unsigned int at = 0u; (look->at == CLI_SERVERS_MAX) && (at < CLI_SERVERS_MAX); at += 1u)
    {
        CliServerRunning *const one = &g_cli_servers.running[at];
        if (!one->used && !one->starting)
        {
            one->starting = 1;
            one->lsp = NULL;
            one->spec = *look->spec;
            look->at = at;
        }
    }
}

// the server that the look found taken out of its place, where it is still there. The call runs as a job of the
// servers' table.
// clangd's starts afresh. Another starts again where its ends allow it. A start again keeps the place for its launch
static void start_retired_job(void *context)
{
    // Explicit cast reads the context as the look
    ServersStartLook *const look = (ServersStartLook *)context;
    CliServerRunning *const one = &g_cli_servers.running[look->at];
    look->retired = one->used && (one->lsp == look->lsp);
    if (!look->retired)
    {
        return;
    }
    one->used = 0;
    look->again = look->clangd || EMBED_CALL(start_again, ServersStartCtx, .tool = look->spec->tool);
    one->starting = look->again;
    one->lsp = NULL;
}

// A launch that ends: the place it holds and the server, CLI_SERVERS_MAX and NULL where it has none. Then its spec,
// and why it failed, NULL where it started
typedef struct
{
    unsigned int at;
    CliLsp *lsp;
    const CliServerSpec *spec;
    const char *failed;
} ServersStartPlaced;

// the server of a launch put in the place it holds, or the place given back and why the toolchain failed recorded.
// The call runs as a job of the servers' table
static void start_placed_job(void *context)
{
    // Explicit cast reads the context as the launch
    const ServersStartPlaced *const placed = (const ServersStartPlaced *)context;
    if (placed->failed != NULL)
    {
        EMBED_CALL(start_failure, ServersStartCtx, .tool = placed->spec->tool, .err_msg = placed->failed);
    }
    if (placed->at == CLI_SERVERS_MAX)
    {
        return;
    }
    CliServerRunning *const one = &g_cli_servers.running[placed->at];
    one->starting = 0;
    one->used = (placed->lsp != NULL);
    one->lsp = placed->lsp;
    one->waits = 0u;
    one->pending_requests = 0ULL;
    one->quiet_from = cli_clock_milliseconds();
}

// A start's look at the tree it serves: the tree, and the servers of another tree taken out, with their count
typedef struct
{
    const char *root;
    CliLsp *taken[CLI_SERVERS_MAX];
    unsigned int count;
} ServersStartRoot;

// the tree that the servers serve made `root`, every running server taken out where it served another, as a job of the
// servers' table
static void start_rooted_job(void *context)
{
    // Explicit cast reads the context as the look at the tree
    ServersStartRoot *const rooted = (ServersStartRoot *)context;
    if (cellul.eq(&(CatenaFinitaCfg){.src = g_cli_servers.root, .other = rooted->root, .cap = CLI_POOL_BYTES}))
    {
        return;
    }
    rooted->count = cli_servers_running_taken(rooted->taken);
    VerbaLinea line = {g_cli_servers.root, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, rooted->root);
    (void)mmgr_line_finish(&line);
}

// A refresh of the compile database: the tree, and whether its database changed
typedef struct
{
    const char *root;
    int refreshed;
} ServersStartDatabase;

// the compile database of the tree read and compared with the one read before, as a job of the database's ring
static void start_database_job(void *context)
{
    // Explicit cast reads the context as the refresh
    ServersStartDatabase *const database = (ServersStartDatabase *)context;
    database->refreshed = EMBED_CALL(cli_compile_db_root_database.refresh, CliCompileDbRootDatabaseCfg,
                                     .root = database->root, .database = &s_database);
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
    // the servers of another tree taken out in a job and stopped after it
    ServersStartRoot rooted;
    memor.set(&(MemoriaCfg){.dst = &rooted, .val = 0, .bytes = sizeof(rooted)});
    rooted.root = root;
    cli_servers_table_run(start_rooted_job, &rooted);
    for (unsigned int at = 0u; at < rooted.count; at += 1u)
    {
        EMBED_CALL(cli_lsp_context.stop, CliLspContextCfg, .lsp = rooted.taken[at]);
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = rooted.taken[at]);
    }
    // the files that a server had open when it ended or started afresh, for the one that this start launches
    CliKeyed reopen;
    memor.set(&(MemoriaCfg){.dst = &reopen, .val = 0, .bytes = sizeof(reopen)});
    EMBED_CALL(cli_keyed_name.begin, CliKeyedNameCfg, .keyed_out = &reopen, .name = "files to open again",
               .entries_max = 256u);
    // the place looked at until the start holds it. The call waits outside any job for a launch of the tool that
    // goes on. It reads the wake before the look, so that no launch that ends between them goes unseen
    ServersStartLook look;
    look.state = SERVERS_LOOK_STARTING;
    while (look.state != SERVERS_LOOK_RESERVED)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_placed);
        memor.set(&(MemoriaCfg){.dst = &look, .val = 0, .bytes = sizeof(look)});
        look.spec = spec;
        cli_servers_table_run(start_looked_job, &look);
        if (look.state == SERVERS_LOOK_STARTING)
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_placed, .seen = seen);
            continue;
        }
        if (look.state == SERVERS_LOOK_FAILED)
        {
            mmgr_line_put(err_msg, look.failed);
            EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &reopen);
            return NULL;
        }
        if (look.state == SERVERS_LOOK_RESERVED)
        {
            continue;
        }
        // a running server: the look's reference is the caller's where it lives and needs no fresh start
        CliLsp *const server = look.lsp;
        const int alive = EMBED_CALL(cli_lsp_context.alive, CliLspContextCfg, .lsp = server);
        ServersStartDatabase database = {root, 0};
        if (alive && (cellul.eq(&(CatenaFinitaCfg){.src = spec->program, .other = "clangd", .cap = CLI_POOL_BYTES})))
        {
            cli_job_ring_run(&s_database_jobs, start_database_job, &database);
        }
        if (alive && !database.refreshed)
        {
            EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &reopen);
            return server;
        }
        look.clangd = database.refreshed;
        cli_servers_table_run(start_retired_job, &look);
        if (!look.retired)
        {
            EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
            continue;
        }
        if (!look.again)
        {
            char why[CLI_LSP_COMPLAINT];
            VerbaLinea complaint = {why, sizeof(why), 0ULL};
            EMBED_CALL(cli_lsp_path_out.complaint, CliLspPathOutCfg, .lsp = server, .out = &complaint);
            cli_message_put(&(CliMessageCfg){
                .id = "servers-start.ended-times-within-s",
                .out = err_msg,
                .names = (const char *const[]){"program"},
                .values = (const char *const[]){spec->program},
                .count = 1u,
                .number_names = (const char *const[]){"u", "u2"},
                .numbers = (const unsigned long long[]){(unsigned long long)(CLI_SERVERS_RESTARTS + 1u),
                                                        (unsigned long long)(CLI_SERVERS_RESTARTS_WITHIN / 1000u)},
                .number_count = 2u});
            if (complaint.at > 0u)
            {
                mmgr_line_put(err_msg, ": ");
                mmgr_line_put_n(err_msg, why, complaint.at);
            }
            (void)mmgr_line_finish(err_msg);
            ServersStartPlaced failure = {CLI_SERVERS_MAX, NULL, spec, err_msg->out};
            cli_servers_table_run(start_placed_job, &failure);
            // the look's reference and the place's go back, and the server stays stopped, and its dot shows the failure
            EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
            EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
            EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = spec->tool, .role = CLI_OVERSEER_SERVER,
                       .event = CLI_OVERSEER_FAILED);
            EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &reopen);
            return NULL;
        }
        // the server's open files kept for the launch. clangd's stop takes the place's reference, and an ended server
        // gives it back here. The look's reference goes back after
        EMBED_CALL(cli_lsp_context.open_each, CliLspContextCfg, .lsp = server, .each = start_reopen_store,
                   .context = &reopen);
        if (look.clangd)
        {
            EMBED_CALL(cli_servers_path_lsp_internal.stop_later, CliServersPathLspCtx, .lsp = server);
        }
        else
        {
            EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
        }
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
        look.state = SERVERS_LOOK_RESERVED;
    }
    // the launch, outside any job. Its server goes in the place that the start holds, with the place's reference
    CliLsp *const server = EMBED_CALL(cli_servers_root_internal.launch, CliServersRootCtx, .root = root,
                                      .spec_read = spec, .sink = args->sink, .err_msg = err_msg);
    if (server == NULL)
    {
        (void)mmgr_line_finish(err_msg);
        ServersStartPlaced failure = {look.at, NULL, spec, err_msg->out};
        cli_servers_table_run(start_placed_job, &failure);
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_placed);
        EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &reopen);
        return NULL;
    }
    for (unsigned int one = 0u; one < reopen.entries; one += 1u)
    {
        CliKeyedEntry entry = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = reopen.page[one / CLI_KEYED_PAGE],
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
    EMBED_CALL(cli_keyed_name.clear, CliKeyedNameCfg, .keyed_out = &reopen);
    ServersStartPlaced placed = {look.at, server, spec, NULL};
    cli_servers_table_run(start_placed_job, &placed);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_placed);
    EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = server);
    return server;
}
