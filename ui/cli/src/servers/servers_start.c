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
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/code/symbols.h"
#include "../../../../includes/command_line/command_line_base.h"
#include "../../../../includes/container/container.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/machine/settings.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/plugins/plugins.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/servers/lsp.h"
#include "../../../../includes/servers/servers.h"
#include "../../../../includes/servers/servers_internal.h"
#include "../../../../includes/text/keyed.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "../builds/builds.h"
#include "../builds/compile_db.h"
#include "../code/python_paths.h"
#include "../code/schema.h"
#include "../machine/overseer.h"
#include "../machine/trust.h"
#include "../toolchains/checkers.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "embed_types.h"

// `run` with `context` run as one job of the servers' table. Every read and write of `running`, `failed`,
// `restarted`, `restarts` and `root` of s_servers runs in such a job, and no job of it waits on a launch
// (servers_start.c)
static void servers_table_run(void (*run)(void *context), void *context);
// every running server taken out of its place into `taken`, sized for SERVERS_MAX, with the failures and the
// restarts forgotten: their count. The call runs in a job of the servers' table (servers_start.c)
static unsigned int servers_running_taken(Lsp **taken);
static void servers_tree_checked(const char *checked_root, const ServersSink *sink);
// `run` with `context` run as one job of the stores ring, which every read and write of the servers' shared stores
// runs in. The stores are the diagnostics published, the checkers' findings and the names that builds give. Also the
// names supplied, the editor's texts and the parses. No sink call and no send runs in one. Then a put, a remove and a
// clear of one of them, each one job (servers_start.c)
static void servers_stores_run(void (*run)(void *context), void *context);
static int servers_store_put(const KeyedKeyAdjacentCfg *args);
static void servers_store_removed(const KeyedKeyAdjacentCfg *args);
static void servers_store_cleared(const KeyedNameCfg *args);
// what a server sends with no request, with its context where it goes (servers_start.c). That is the diagnostics of a
// file, an edit to make, the settings that it requests, and the hints and tokens to request again
static void servers_recv(const LspRecvCfg *args);
// every file named `name` in the tree at `root`, outside the folders that a build writes, and at max six folders down.
// The call sorts them, and writes them as a JSON array into `out` (servers_start.c)
static void servers_projects_in(const ServersRootOutCtx *args);
// the diagnostics of a file, passed on whole (servers_start.c). First come those of its server, less some of its
// reports. Those are the reports of an attribute that the family of a class sets, and of a name that a build tool gives
// the file. Then come those of each checker
static void servers_emit_file(const ServersSinkKeyCtx *args);
// the findings of a checker, stored, `[[path, [diagnostic]]]` (servers_start.c). The call passes on the diagnostics
// of each file whose findings changed. Where `always`, it passes on every file that they name, changed or the same, as
// a file that the editor opens gets its findings
static void servers_findings_store(const ServersSizeCtx *args);

// the diagnostics of each file whose server reports that a class has no such attribute, passed on whole again
// (servers_start.c). The call does this as what the family of a class sets moves
static void servers_emit_reporting_attributes(const ServersSinkKeyCtx *args);

// a file of `language` that the editor opens, passed to each plugin server that serves the language. The return is 1
// where one took it (servers_start.c)
static int servers_plugins_open(const ServersPathSizeLanguageCtx *args);
// the new text of the file, sent to each that has it open
static void servers_plugins_change(const ServersPathSizeLanguageCtx *args);
// the server of plugin `id`, referenced. The return is NULL with the reason where none runs (servers_start.c)
static Lsp *servers_plugin_get(const ServersErrMsgServerCtx *args);
// the next plugin server from the place `at` that has `path` open, referenced, with the id of its plugin into `id`,
// sized for NAME_MAX_LEN, and `at` moved past it. The return is NULL where no server remains
static Lsp *servers_plugin_owner_get(const ServersPathIdCtx *args);
// a run of the checker `id` over the file of `key`, counted. The return is its number. A later run of the same checker
// over the same file replaces it (servers_start.c)
static unsigned long long servers_run_count(const ServersKeyCtx *args);
// whether the run `run` is still the last
static int servers_run_last(const ServersKeyCtx *args);
// each file that `server` has open and the check does not take, given to it again, thus it reads it against what
// changed under it
static void servers_reread_open(const ServersServerCommandCtx *args);
// the files that the editor opens and the check took, let go of the check
static void servers_let_go_clear(const ServersKeyCheckerCtx *args);
// the wait of the check on a file, by its key, which the first diagnostics of its server wake
static void servers_wake(const ServersKeyCheckerCtx *args);
// the diagnostics `all`, `size` bytes, moved to the lines of the file of `key`. The checker that gathers its
// diagnostics a window of its slices at a time takes them, in place of those of last time. Its wait wakes. The return
// is 1, or 0 where no checker gathers them, and those who got them pass them on
static int servers_gather(const ServersSizeKeyCtx *args);
// the collection of the diagnostics of the file of `key`, ended as the editor takes it
static void servers_gathering_end(const ServersKeyCheckerCtx *args);
// whether the check lets go of a file whose diagnostics come empty, as it closes it. The return is 1 where the call
// does not pass them on
static int servers_letting_go(const ServersKeyCheckerCtx *args);
// whether something woke that checker since
static int servers_was_wake(const ServersKeyCheckerCtx *args);
// the file of `key`, let go as the check lets go of one
static void servers_let_go_get(const ServersKeyCheckerCtx *args);
// whether a line that includes, imports or uses another names `size` bytes of `stem` as a word (servers_start.c)
static int servers_line_names(const ServersSizeLengthCtx *args);
// the attribute and the class that a report of a server names, where a class has no such attribute (servers_start.c).
// Pyright writes it as `Cannot access attribute "name" for class "Class*"`. Each comes with its size. The return is 1,
// or 0 where the report is none
static int servers_attribute_get(const ServersLengthCtx *args);

typedef struct
{
    void (*recv)(const LspRecvCfg *args);
} LspRecvNs;
EMBED_TABLE_LAYOUT(LspRecvNs, recv);
EMBED_TABLE_STORAGE LspRecvNs lsp_recv EMBED_UNUSED = {
    .recv = servers_recv,
};

typedef struct
{
    void (*projects_in)(const ServersRootOutCtx *args);
} ServersRootOutNs;
EMBED_TABLE_LAYOUT(ServersRootOutNs, projects_in);
EMBED_TABLE_STORAGE ServersRootOutNs servers_root_out_internal EMBED_UNUSED = {
    .projects_in = servers_projects_in,
};

typedef struct
{
    int (*capable_command)(const ServersServerCommandCtx *args);
    void (*reread_open)(const ServersServerCommandCtx *args);
} ServersServerCommandNs;
EMBED_TABLE_LAYOUT(ServersServerCommandNs, capable_command, reread_open);
EMBED_TABLE_STORAGE ServersServerCommandNs servers_server_command_internal EMBED_UNUSED = {
    .capable_command = servers_capable_command,
    .reread_open = servers_reread_open,
};

typedef struct
{
    int (*cut_send)(const ServersErrMsgServerCtx *args);
    Lsp *(*plugin_get)(const ServersErrMsgServerCtx *args);
} ServersErrMsgServerNs;
EMBED_TABLE_LAYOUT(ServersErrMsgServerNs, cut_send, plugin_get);
EMBED_TABLE_STORAGE ServersErrMsgServerNs servers_err_msg_server_internal EMBED_UNUSED = {
    .cut_send = servers_cut_send,
    .plugin_get = servers_plugin_get,
};

typedef struct
{
    void (*emit_file)(const ServersSinkKeyCtx *args);
    void (*emit_reporting_attributes)(const ServersSinkKeyCtx *args);
} ServersSinkKeyNs;
EMBED_TABLE_LAYOUT(ServersSinkKeyNs, emit_file, emit_reporting_attributes);
EMBED_TABLE_STORAGE ServersSinkKeyNs servers_sink_key_internal EMBED_UNUSED = {
    .emit_file = servers_emit_file,
    .emit_reporting_attributes = servers_emit_reporting_attributes,
};

typedef struct
{
    void (*findings_store)(const ServersSizeCtx *args);
} ServersSizeNs;
EMBED_TABLE_LAYOUT(ServersSizeNs, findings_store);
EMBED_TABLE_STORAGE ServersSizeNs servers_size_internal EMBED_UNUSED = {
    .findings_store = servers_findings_store,
};

typedef struct
{
    int (*plugins_open)(const ServersPathSizeLanguageCtx *args);
    void (*plugins_change)(const ServersPathSizeLanguageCtx *args);
} ServersPathSizeLanguageNs;
EMBED_TABLE_LAYOUT(ServersPathSizeLanguageNs, plugins_open, plugins_change);
EMBED_TABLE_STORAGE ServersPathSizeLanguageNs servers_path_size_language_internal EMBED_UNUSED = {
    .plugins_open = servers_plugins_open,
    .plugins_change = servers_plugins_change,
};

typedef struct
{
    Lsp *(*plugin_owner_get)(const ServersPathIdCtx *args);
} ServersPathIdNs;
EMBED_TABLE_LAYOUT(ServersPathIdNs, plugin_owner_get);
EMBED_TABLE_STORAGE ServersPathIdNs servers_path_id_internal EMBED_UNUSED = {
    .plugin_owner_get = servers_plugin_owner_get,
};

typedef struct
{
    unsigned long long (*run_count)(const ServersKeyCtx *args);
    int (*run_last)(const ServersKeyCtx *args);
} ServersKeyNs;
EMBED_TABLE_LAYOUT(ServersKeyNs, run_count, run_last);
EMBED_TABLE_STORAGE ServersKeyNs servers_key_internal EMBED_UNUSED = {
    .run_count = servers_run_count,
    .run_last = servers_run_last,
};

typedef struct
{
    void (*let_go_clear)(const ServersKeyCheckerCtx *args);
    void (*wake)(const ServersKeyCheckerCtx *args);
    void (*gathering_end)(const ServersKeyCheckerCtx *args);
    int (*letting_go)(const ServersKeyCheckerCtx *args);
    int (*was_wake)(const ServersKeyCheckerCtx *args);
    void (*let_go_get)(const ServersKeyCheckerCtx *args);
} ServersKeyCheckerNs;
EMBED_TABLE_LAYOUT(ServersKeyCheckerNs, let_go_clear, wake, gathering_end, letting_go, was_wake, let_go_get);
EMBED_TABLE_STORAGE ServersKeyCheckerNs servers_key_checker_internal EMBED_UNUSED = {
    .let_go_clear = servers_let_go_clear,
    .wake = servers_wake,
    .gathering_end = servers_gathering_end,
    .letting_go = servers_letting_go,
    .was_wake = servers_was_wake,
    .let_go_get = servers_let_go_get,
};

typedef struct
{
    int (*gather)(const ServersSizeKeyCtx *args);
} ServersSizeKeyNs;
EMBED_TABLE_LAYOUT(ServersSizeKeyNs, gather);
EMBED_TABLE_STORAGE ServersSizeKeyNs servers_size_key_internal EMBED_UNUSED = {
    .gather = servers_gather,
};

typedef struct
{
    int (*line_names)(const ServersSizeLengthCtx *args);
} ServersSizeLengthNs;
EMBED_TABLE_LAYOUT(ServersSizeLengthNs, line_names);
EMBED_TABLE_STORAGE ServersSizeLengthNs servers_size_length_internal EMBED_UNUSED = {
    .line_names = servers_line_names,
};

typedef struct
{
    int (*attribute_get)(const ServersLengthCtx *args);
} ServersLengthNs;
EMBED_TABLE_LAYOUT(ServersLengthNs, attribute_get);
EMBED_TABLE_STORAGE ServersLengthNs servers_length_internal EMBED_UNUSED = {
    .attribute_get = servers_attribute_get,
};

// the max files the editor has open
#define CLI_SERVERS_TEXTS 4096u

// the max files whose diagnostics the code stores, and the max bytes that a report writes for each stored byte of it.
// An empty report and its comma are 3 bytes, and it writes every member of a diagnostic
#define CLI_SERVERS_PUBLISHED_MAX (1u << 16u)

static ServersState s_servers = {0};

// the texts of the files that the editor has open, by their keys with their paths (servers_start.c)
static Keyed s_servers_texts = {"editor texts", {NULL}, 0u, CLI_SERVERS_TEXTS};

// the parses as last read, by their keys with the hashes of their texts
static Keyed s_servers_parses = {"parses", {NULL}, 0u, CLI_SERVERS_TEXTS};

// the diagnostics of each file as its server last gave them (servers_start.c). Each is a JSON
// array by its key with its URI
static Keyed s_servers_published = {"published diagnostics", {NULL}, 0u, CLI_SERVERS_PUBLISHED_MAX};

// the findings of the checkers, by the key of the file. Each is a JSON object of the
// array of each checker by its id, its ids in order, with the URI
static Keyed s_servers_checked = {"checkers' findings", {NULL}, 0u, CLI_SERVERS_PUBLISHED_MAX};

// the names that a build tool gives the file, by its key, one to a line
static Keyed s_servers_input = {"names build tools give", {NULL}, 0u, 4096u};

// what the family of each Python class sets, `class attribute` one to a line, by the key of the file
static Keyed s_servers_supplied = {"names supplied", {NULL}, 0u, CLI_SERVERS_PUBLISHED_MAX};

static const char *const s_servers_methods[SERVERS_METHODS] = {
    "textDocument/publishDiagnostics",
    "workspace/applyEdit",
    "workspace/configuration",
    "workspace/inlayHint/refresh",
    "workspace/semanticTokens/refresh",
    "window/workDoneProgress/create",
    "$/progress",
    "window/logMessage",
    "window/showMessage",
};

// The jobs of the servers' table, one at a time, on a claim and job ring of their own. The wake moves as a launch
// puts its server in its place or gives its place back
static JobRing s_table_jobs = JOB_RING_INIT(s_table_jobs);
static Wake s_placed = WAKE_INIT;

static void servers_table_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_table_jobs, run, context);
}

// the tree and the sink of the servers copied out, as a job of the servers' table
static void start_tree_job(void *context)
{
    // Explicit cast reads the context as the copy
    ServersTree *const tree = (ServersTree *)context;
    memor.cpy(&(MemoriaCfg){.dst = tree->root, .src = s_servers.root, .bytes = PATH_MAX_LEN});
    memor.cpy(&(MemoriaCfg){.dst = tree->checked_root, .src = s_servers.checked_root, .bytes = PATH_MAX_LEN});
    tree->sink = s_servers.sink;
    tree->has_sink = s_servers.has_sink;
}

void servers_tree_read(ServersTree *tree)
{
    servers_table_run(start_tree_job, tree);
}

// the tree checked and the sink of a file that opens written, as a job of the servers' table
static void start_checked_job(void *context)
{
    // Explicit cast reads the context as the tree and the sink to write
    const ServersTree *const tree = (const ServersTree *)context;
    s_servers.sink = tree->sink;
    s_servers.has_sink = 1;
    VerbaLinea checked = {s_servers.checked_root, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&checked, tree->checked_root);
    (void)mmgr_line_finish(&checked);
}

static void servers_tree_checked(const char *checked_root, const ServersSink *sink)
{
    // the checkers named read again as a file opens in another tree
    ServersTree before;
    servers_tree_read(&before);
    if (!cellul.eq(&(CatenaFinitaCfg){.src = before.checked_root, .other = checked_root, .cap = POOL_BYTES}))
    {
        servers_checkers_named();
    }
    ServersTree tree;
    memor.set(&(MemoriaCfg){.dst = &tree, .val = 0, .bytes = sizeof(tree)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = tree.checked_root, .src = checked_root, .cap = PATH_MAX_LEN});
    tree.sink = *sink;
    servers_table_run(start_checked_job, &tree);
}

// The compile database that the refresh of clangd compares with, read and written in jobs of a ring of its own
static CliDatabase s_database;
static JobRing s_database_jobs = JOB_RING_INIT(s_database_jobs);

typedef struct
{
    const Json *json;
    unsigned int object;
    const char *name;
    char *out;
    unsigned long long capacity;
    unsigned int tool_u32;
    unsigned int server;
    ServerSpec *spec;
    const char *tool;
    const char *err_msg;
    char (*rows)[PATH_MAX_LEN];
    unsigned int *row_count;
} ServersStartCtx;

// The folders of the list `name` of the box at `object`, a map by system, copied into `rows`, their count into
// `row_count`. 1, or 0 where the list names more than BOX_MORE
EMBED_INLINE int start_box_list(const ServersStartCtx *args)
{
    ToolchainsPaths folders = {NULL, 0u, 0u};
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
    const unsigned long long copied_len = ((text != NULL) && (size < args->capacity)) ? size : 0ULL;
    memor.cpy(&(MemoriaCfg){.dst = args->out, .src = (text != NULL) ? text : "", .bytes = (embed_word)copied_len});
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
    memor.set(&(MemoriaCfg){.dst = args->spec, .val = 0, .bytes = sizeof(*args->spec)});
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->tool_u32, .name = "id",
               .out = args->spec->tool, .capacity = sizeof(args->spec->tool));
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->tool_u32, .name = "name",
               .out = args->spec->name, .capacity = sizeof(args->spec->name));
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->server, .name = "program",
               .out = args->spec->program, .capacity = sizeof(args->spec->program));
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
        if ((text != NULL) && (size < sizeof(args->spec->arg[0])))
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
        if ((text != NULL) && (size < NAME_MAX_LEN))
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
        if ((text != NULL) && (size < NAME_MAX_LEN) &&
            (cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}) < sizeof(args->spec->id_extension[0])))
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
               .out = args->spec->setup, .capacity = sizeof(args->spec->setup));
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->server, .name = "projects",
               .out = args->spec->projects, .capacity = sizeof(args->spec->projects));
    EMBED_CALL(start_string, ServersStartCtx, .json = json, .object = args->server, .name = "checks",
               .out = args->spec->checks, .capacity = sizeof(args->spec->checks));
    EMBED_CALL(start_json, ServersStartCtx, .json = json, .object = args->server, .name = "blocked",
               .out = args->spec->blocked_args, .capacity = sizeof(args->spec->blocked_args));
    EMBED_CALL(start_json, ServersStartCtx, .json = json, .object = args->server, .name = "trusted",
               .out = args->spec->trusted, .capacity = sizeof(args->spec->trusted));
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
               .out = args->spec->build_setting, .capacity = sizeof(args->spec->build_setting));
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
            found = (text != NULL) &&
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
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return found;
}

void servers_id_get(const ServersPathLanguageCtx *args)
{
    const char *const dot =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->path,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .byte = '.');
    const char *const slash =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->path,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .byte = '/');
    const char *const back =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = args->path,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .byte = '\\');
    const int named = (dot != NULL) && ((slash == NULL) || (dot > slash)) && ((back == NULL) || (dot > back));
    char extension[32] = {0};
    if (named)
    {
        (void)EMBED_CALL(text_out_capacity.lowered_into, TextOutCapacityCfg, .out_capacity = extension,
                         .capacity = sizeof(extension), .text = dot + 1);
    }
    VerbaLinea line = {args->id_out, NAME_MAX_LEN, 0ULL};
    for (unsigned int at = 0u; at < args->spec_read->ids; at += 1u)
    {
        if (cellul.eq(
                &(CatenaFinitaCfg){.src = args->spec_read->id_extension[at], .other = extension, .cap = POOL_BYTES}))
        {
            mmgr_line_put(&line, args->spec_read->id_name[at]);
            (void)mmgr_line_finish(&line);
            return;
        }
    }
    mmgr_line_put(&line, args->language);
    (void)mmgr_line_finish(&line);
}

static Lsp *cli_servers_owner_get_run(const ServersPathLspCtx *args)
{
    const char *path = args->path;
    Lsp *found = NULL;
    unsigned int at = 0u;
    while ((found == NULL) && (at < SERVERS_MAX))
    {
        ServerRunning *const one = &s_servers.running[at];
        if (one->used && EMBED_CALL(lsp_path_out.has, LspPathOutCfg, .lsp = one->lsp, .path = path))
        {
            found = one->lsp;
            EMBED_CALL(lsp_context.ref, LspContextCfg, .lsp = found);
        }
        at += 1u;
    }
    return found;
}

// One call of servers_owner_get as a job of the servers_table: its arguments, and its result as the job ends
typedef struct
{
    const ServersPathLspCtx *args;
    Lsp *result;
} CliServersTableJobServersOwnerGet;

// the job of servers_owner_get, run by the thread that holds the claim of the servers_table
static void cli_servers_owner_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliServersTableJobServersOwnerGet *const call = (CliServersTableJobServersOwnerGet *)context;
    call->result = cli_servers_owner_get_run(call->args);
}

Lsp *servers_owner_get(const ServersPathLspCtx *args)
{
    CliServersTableJobServersOwnerGet call = {args, 0};
    servers_table_run(cli_servers_owner_get_job, &call);
    return call.result;
}

static int cli_servers_slicing_run(const ServersCtx *args)
{
    int slicing = 0;
    for (unsigned int at = 0u; at < SERVERS_MAX; at += 1u)
    {
        const ServerRunning *const one = &s_servers.running[at];
        slicing |= one->used && (one->lsp == args->server_read) && one->spec.slices;
    }
    return slicing;
}

// One call of servers_slicing as a job of the servers_table: its arguments, and its result as the job ends
typedef struct
{
    const ServersCtx *args;
    int result;
} CliServersTableJobServersSlicing;

// the job of servers_slicing, run by the thread that holds the claim of the servers_table
static void cli_servers_slicing_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliServersTableJobServersSlicing *const call = (CliServersTableJobServersSlicing *)context;
    call->result = cli_servers_slicing_run(call->args);
}

int servers_slicing(const ServersCtx *args)
{
    CliServersTableJobServersSlicing call = {args, 0};
    servers_table_run(cli_servers_slicing_job, &call);
    return call.result;
}

// a file that a server had open, kept for the one started after it
static void start_reopen_store(const EachPathTextLengthCfg *args)
{
    const char *text = args->text;
    // Explicit cast reads the context as the files of the start
    Keyed *const reopen = (Keyed *)args->context;
    (void)EMBED_CALL(keyed_key_adjacent.put, KeyedKeyAdjacentCfg, .keyed_out = reopen, .key = args->path,
                     .adjacent_value = "", .text = text, .size_value = args->length);
}

// the place of `tool`'s server, one that runs or one that a launch holds: its place, SERVERS_MAX where it has
// none. The call runs in a job of the servers' table
EMBED_INLINE unsigned int start_running(const ServersStartCtx *args)
{
    for (unsigned int at = 0u; at < SERVERS_MAX; at += 1u)
    {
        if ((s_servers.running[at].used || s_servers.running[at].starting) &&
            (cellul.eq(
                &(CatenaFinitaCfg){.src = s_servers.running[at].spec.tool, .other = args->tool, .cap = POOL_BYTES})))
        {
            return at;
        }
    }
    return SERVERS_MAX;
}

// why the toolchain `tool` failed, NULL where it did not. The call runs in a job of the servers' table
EMBED_INLINE const char *start_fail(const ServersStartCtx *args)
{
    for (unsigned int at = 0u; at < s_servers.failed; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_servers.failed_tool[at], .other = args->tool, .cap = POOL_BYTES}))
        {
            return s_servers.failed_msg[at];
        }
    }
    return NULL;
}

// why the toolchain `tool` failed recorded. The call runs in a job of the servers' table
EMBED_INLINE void start_failure(const ServersStartCtx *args)
{
    unsigned int at = 0u;
    while ((at < s_servers.failed) &&
           (!cellul.eq(&(CatenaFinitaCfg){.src = s_servers.failed_tool[at], .other = args->tool, .cap = POOL_BYTES})))
    {
        at += 1u;
    }
    if (at == SERVERS_FAILED)
    {
        return;
    }
    s_servers.failed += (at == s_servers.failed) ? 1u : 0u;
    VerbaLinea line = {s_servers.failed_tool[at], NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->tool);
    (void)mmgr_line_finish(&line);
    VerbaLinea why = {s_servers.failed_msg[at], sizeof(s_servers.failed_msg[at]), 0ULL};
    mmgr_line_put(&why, args->err_msg);
    (void)mmgr_line_finish(&why);
}

// whether the call may start again the server of the toolchain `tool`, which ended. The call counts its end, in a
// job of the servers' table
EMBED_INLINE int start_again(const ServersStartCtx *args)
{
    unsigned int at = 0u;
    while ((at < s_servers.restarted) &&
           (!cellul.eq(&(CatenaFinitaCfg){.src = s_servers.restart_tool[at], .other = args->tool, .cap = POOL_BYTES})))
    {
        at += 1u;
    }
    if (at == SERVERS_FAILED)
    {
        return 1;
    }
    if (at == s_servers.restarted)
    {
        VerbaLinea line = {s_servers.restart_tool[at], NAME_MAX_LEN, 0ULL};
        mmgr_line_put(&line, args->tool);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(container_restarts.restarts_init, ContainerRestartsCfg, .restarts = &s_servers.restarts[at],
                   .max = SERVERS_RESTARTS, .within = SERVERS_RESTARTS_WITHIN);
        s_servers.restarted += 1u;
    }
    return EMBED_CALL(container_restarts_at.restarts_dy, ContainerRestartsAtCfg, .restarts = &s_servers.restarts[at],
                      .at = clock_milliseconds());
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
    const ServerSpec *spec;
    unsigned int at;
    int state;
    Lsp *lsp;
    char failed[1024];
    int clangd;
    int retired;
    int again;
} ServersStartLook;

// the place of the toolchain's server looked at, as a job of the servers' table. A running server comes back
// referenced. A place that a launch holds sends the caller to wait. Else a failure comes back, or the look reserves a
// free place for the caller's launch, SERVERS_MAX where every place is in use
static void start_looked_job(void *context)
{
    // Explicit cast reads the context as the look
    ServersStartLook *const look = (ServersStartLook *)context;
    const char *const tool = look->spec->tool;
    look->at = EMBED_CALL(start_running, ServersStartCtx, .tool = tool);
    if (look->at < SERVERS_MAX)
    {
        ServerRunning *const one = &s_servers.running[look->at];
        look->state = one->starting ? SERVERS_LOOK_STARTING : SERVERS_LOOK_RUNNING;
        look->lsp = one->starting ? NULL : one->lsp;
        if (look->lsp != NULL)
        {
            EMBED_CALL(lsp_context.ref, LspContextCfg, .lsp = look->lsp);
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
    for (unsigned int at = 0u; (look->at == SERVERS_MAX) && (at < SERVERS_MAX); at += 1u)
    {
        ServerRunning *const one = &s_servers.running[at];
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
    ServerRunning *const one = &s_servers.running[look->at];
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

// A launch that ends: the place it holds and the server, SERVERS_MAX and NULL where it has none. Then its spec,
// and why it failed, NULL where it started
typedef struct
{
    unsigned int at;
    Lsp *lsp;
    const ServerSpec *spec;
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
    if (placed->at == SERVERS_MAX)
    {
        return;
    }
    ServerRunning *const one = &s_servers.running[placed->at];
    one->starting = 0;
    one->used = (placed->lsp != NULL);
    one->lsp = placed->lsp;
    one->waits = 0u;
    one->pending_requests = 0ULL;
    one->quiet_from = clock_milliseconds();
}

// A start's look at the tree it serves: the tree, and the servers of another tree taken out, with their count
typedef struct
{
    const char *root;
    Lsp *taken[SERVERS_MAX];
    unsigned int count;
} ServersStartRoot;

// the tree that the servers serve made `root`, every running server taken out where it served another, as a job of the
// servers' table
static void start_rooted_job(void *context)
{
    // Explicit cast reads the context as the look at the tree
    ServersStartRoot *const rooted = (ServersStartRoot *)context;
    if (cellul.eq(&(CatenaFinitaCfg){.src = s_servers.root, .other = rooted->root, .cap = POOL_BYTES}))
    {
        return;
    }
    rooted->count = servers_running_taken(rooted->taken);
    VerbaLinea line = {s_servers.root, PATH_MAX_LEN, 0ULL};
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

Lsp *servers_server(const ServersLanguageCtx *args)
{
    const char *root = args->root;
    ServerSpec *spec = args->spec;
    VerbaLinea *err_msg = args->err_msg;
    if (!EMBED_CALL(servers_language_internal.spec_for, ServersLanguageCtx, .language = args->language, .spec = spec))
    {
        return NULL;
    }
    // the servers of another tree taken out in a job and stopped after it
    ServersStartRoot rooted;
    memor.set(&(MemoriaCfg){.dst = &rooted, .val = 0, .bytes = sizeof(rooted)});
    rooted.root = root;
    servers_table_run(start_rooted_job, &rooted);
    for (unsigned int at = 0u; at < rooted.count; at += 1u)
    {
        EMBED_CALL(lsp_context.stop, LspContextCfg, .lsp = rooted.taken[at]);
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = rooted.taken[at]);
    }
    // the files that a server had open when it ended or started afresh, for the one that this start launches
    Keyed reopen;
    memor.set(&(MemoriaCfg){.dst = &reopen, .val = 0, .bytes = sizeof(reopen)});
    EMBED_CALL(keyed_name.begin, KeyedNameCfg, .keyed_out = &reopen, .name = "files to open again",
               .entries_max = 256u);
    // the place looked at until the start holds it. The call waits outside any job for a launch of the tool that
    // goes on. It reads the wake before the look, so that no launch that ends between them goes unseen
    ServersStartLook look;
    look.state = SERVERS_LOOK_STARTING;
    while (look.state != SERVERS_LOOK_RESERVED)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_placed);
        memor.set(&(MemoriaCfg){.dst = &look, .val = 0, .bytes = sizeof(look)});
        look.spec = spec;
        servers_table_run(start_looked_job, &look);
        if (look.state == SERVERS_LOOK_STARTING)
        {
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_placed, .seen = seen);
            continue;
        }
        if (look.state == SERVERS_LOOK_FAILED)
        {
            mmgr_line_put(err_msg, look.failed);
            EMBED_CALL(keyed_name.clear, KeyedNameCfg, .keyed_out = &reopen);
            return NULL;
        }
        if (look.state == SERVERS_LOOK_RESERVED)
        {
            continue;
        }
        // a running server: the look's reference is the caller's where it lives and needs no fresh start
        Lsp *const server = look.lsp;
        const int alive = EMBED_CALL(lsp_context.alive, LspContextCfg, .lsp = server);
        ServersStartDatabase database = {root, 0};
        if (alive && (cellul.eq(&(CatenaFinitaCfg){.src = spec->program, .other = "clangd", .cap = POOL_BYTES})))
        {
            job_ring_run(&s_database_jobs, start_database_job, &database);
        }
        if (alive && !database.refreshed)
        {
            EMBED_CALL(keyed_name.clear, KeyedNameCfg, .keyed_out = &reopen);
            return server;
        }
        look.clangd = database.refreshed;
        servers_table_run(start_retired_job, &look);
        if (!look.retired)
        {
            EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
            continue;
        }
        if (!look.again)
        {
            char why[LSP_COMPLAINT];
            VerbaLinea complaint = {why, sizeof(why), 0ULL};
            EMBED_CALL(lsp_path_out.complaint, LspPathOutCfg, .lsp = server, .out = &complaint);
            command_line_message_put(&(MessageCfg){
                .id = "servers-start.ended-times-within-s",
                .out = err_msg,
                .names = (const char *const[]){"program"},
                .values = (const char *const[]){spec->program},
                .count = 1u,
                .number_names = (const char *const[]){"u", "u2"},
                .numbers = (const unsigned long long[]){(unsigned long long)(SERVERS_RESTARTS + 1u),
                                                        (unsigned long long)(SERVERS_RESTARTS_WITHIN / 1000u)},
                .number_count = 2u});
            if (complaint.at > 0u)
            {
                mmgr_line_put(err_msg, ": ");
                mmgr_line_put_n(err_msg, why, complaint.at);
            }
            (void)mmgr_line_finish(err_msg);
            ServersStartPlaced failure = {SERVERS_MAX, NULL, spec, err_msg->out};
            servers_table_run(start_placed_job, &failure);
            // the look's reference and the place's go back, and the server stays stopped, and its dot shows the failure
            EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
            EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
            EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = spec->tool, .role = CLI_OVERSEER_SERVER,
                       .event = CLI_OVERSEER_FAILED);
            EMBED_CALL(keyed_name.clear, KeyedNameCfg, .keyed_out = &reopen);
            return NULL;
        }
        // the server's open files kept for the launch. clangd's stop takes the place's reference, and an ended server
        // gives it back here. The look's reference goes back after
        EMBED_CALL(lsp_context.open_each, LspContextCfg, .lsp = server, .each = start_reopen_store, .context = &reopen);
        if (look.clangd)
        {
            EMBED_CALL(servers_path_lsp_internal.stop_later, ServersPathLspCtx, .lsp = server);
        }
        else
        {
            EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
        }
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
        look.state = SERVERS_LOOK_RESERVED;
    }
    // the launch, outside any job. Its server goes in the place that the start holds, with the place's reference
    Lsp *const server = EMBED_CALL(servers_root_internal.launch, ServersRootCtx, .root = root, .spec_read = spec,
                                   .sink = args->sink, .err_msg = err_msg);
    if (server == NULL)
    {
        (void)mmgr_line_finish(err_msg);
        ServersStartPlaced failure = {look.at, NULL, spec, err_msg->out};
        servers_table_run(start_placed_job, &failure);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_placed);
        EMBED_CALL(keyed_name.clear, KeyedNameCfg, .keyed_out = &reopen);
        return NULL;
    }
    for (unsigned int one = 0u; one < reopen.entries; one += 1u)
    {
        KeyedEntry entry = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = reopen.page[one / KEYED_PAGE],
                                .offset = (embed_word)(one % KEYED_PAGE) * sizeof(entry),
                                .dst = &entry,
                                .bytes = sizeof(entry)});
        if (!entry.used)
        {
            continue;
        }
        // the path is the key, read out of the entry's cell; the text goes to the server out of the cell
        char path[PATH_MAX_LEN];
        const unsigned long long path_bytes = (entry.key_size < sizeof(path)) ? entry.key_size : (sizeof(path) - 1u);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = entry.cell, .offset = 0u, .dst = path, .bytes = (embed_word)path_bytes});
        path[path_bytes] = '\0';
        char id[NAME_MAX_LEN];
        EMBED_CALL(servers_path_language_internal.id_get, ServersPathLanguageCtx, .spec_read = spec, .path = path,
                   .language = args->language, .id_out = id);
        char ignored[256];
        VerbaLinea quiet = {ignored, sizeof(ignored), 0ULL};
        (void)EMBED_CALL(lsp_err_msg_text.open, LspErrMsgTextCfg, .lsp = server, .path = path, .language_id = id,
                         .cell = entry.cell, .at = entry.text_at, .length = entry.text_size, .err_msg = &quiet);
    }
    EMBED_CALL(keyed_name.clear, KeyedNameCfg, .keyed_out = &reopen);
    ServersStartPlaced placed = {look.at, server, spec, NULL};
    servers_table_run(start_placed_job, &placed);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_placed);
    EMBED_CALL(lsp_context.ref, LspContextCfg, .lsp = server);
    return server;
}

// A server started. The call finds its program the way that its toolchain finds programs. Its options
// are the projects that it gets, and what a tree adds whose code runs or stays off. Its environment is the PATH that
// every step runs with. Also clangd given the build's database and its compilers, and Visual Studio's environment where
// one is cl

// how many folders below the top a search for projects goes. Also the bytes that the call writes the projects found and
// a server's options in
#define CLI_SERVERS_PROJECT_DEPTH 6u
#define CLI_SERVERS_FOUND_CAPACITY (1ULL << 20u)
#define CLI_SERVERS_OPTIONS_CAPACITY (1ULL << 20u)

// where what each server sends unprompted goes, a place for each server started, taken in turn
static ServersSink s_server_sinks[64];
static embed_atomic_u32 s_server_sink_next;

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

// What a server starts with, a cell taken as it starts and given back once it did: its program's folder, and its words.
// Also the build's database that clangd gets, and the PATH that every step runs with. Then come the folders that its
// box holds beside its own, and the folder of its builds, build/<tool> in the tree
typedef struct
{
    Found found;
    Words words;
    CliDatabase database;
    char path[PATH_TEXT];
    const char *box_read[BOX_MORE];
    const char *box_write[BOX_MORE];
    const char *box_run[BOX_MORE];
    PlatformBox more;
    char built[PATH_MAX_LEN];
} CliServersLaunching;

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

static void servers_projects_in(const ServersRootOutCtx *args)
{
    CliServersProjects projects = {args->name, args->root, 0u, {NULL}, 0u};
    platform_text_begun(&projects.found, CLI_SERVERS_FOUND_CAPACITY, platform_place_g_servers_launch_owner,
                        PLATFORM_TIER_TEMPORARY);
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->root,
                     .each = launch_project_entry, .context_bytess = &projects);
    // the projects in order, each by where it starts among those found
    const unsigned int count = mmgr_line_ok(&projects.found.line) ? projects.count : 0u;
    const char **const found =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(count * sizeof(*found), g_servers_launch_owner) : NULL;
    const unsigned int list_entries = (found != NULL) ? count : 0u;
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

typedef struct
{
    const char *root;
    const ServerSpec *spec;
    VerbaLinea *out;
} ServersLaunchCtx;
// the options that a server starts with: the projects that it gets, then what the tree adds, `null` where neither is
EMBED_INLINE void launch_options(const ServersLaunchCtx *args)
{
    const char *root = args->root;
    VerbaLinea *out = args->out;
    const char *const added = EMBED_CALL(cli_trust_tree_words.block, CliTrustTreeWordsCfg, .tree = root)
                                  ? args->spec->blocked_args
                                  : args->spec->trusted;
    const int adds = (added[0] == '{');
    if ((args->spec->projects[0] == '\0') && !adds)
    {
        mmgr_line_put(out, "null");
        return;
    }
    mmgr_line_ch(out, '{');
    int members = 0;
    if (args->spec->projects[0] != '\0')
    {
        mmgr_line_put(out, "\"linkedProjects\":");
        EMBED_CALL(servers_root_out_internal.projects_in, ServersRootOutCtx, .root = root, .name = args->spec->projects,
                   .out = out);
        members = 1;
    }
    if (adds)
    {
        unsigned long long from = 1ULL;
        unsigned long long to = cellul.len(&(CatenaFinitaCfg){.src = added, .cap = POOL_BYTES});
        to -= ((to > 1u) && (added[to - 1u] == '}')) ? 1u : 0u;
        unsigned long long inner_from = 0ULL;
        unsigned long long inner_to = 0ULL;
        EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = added + from, .size = to - from,
                   .from_u64s = &inner_from, .to_u64s = &inner_to);
        if (inner_to > inner_from)
        {
            mmgr_line_put(out, members ? "," : "");
            mmgr_line_put_n(out, added + from + inner_from, inner_to - inner_from);
        }
    }
    mmgr_line_ch(out, '}');
}

Lsp *servers_launch(const ServersRootCtx *args)
{
    const char *root = args->root;
    VerbaLinea *err_msg = args->err_msg;
    Json manifest_json;
    const unsigned int manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                             .json_out = &manifest_json, .nodes_more = 0u, .text_more = 0ULL);
    char quiet[256];
    VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
    const unsigned int tool =
        EMBED_CALL(toolchains_json_manifest.tool, ToolchainsJsonManifestCfg, .json_out = &manifest_json,
                   .manifest = manifest, .id = args->spec_read->tool, .err_msg = &ignored);
    CliServersLaunching *const launching =
        g_platform_guard->temporary_buf_alloc(sizeof(*launching), g_servers_launch_owner);
    if (launching != NULL)
    {
        memor.set(&(MemoriaCfg){.dst = &launching->found, .val = 0, .bytes = sizeof(launching->found)});
    }
    if ((launching != NULL) && (tool != JSON_NONE))
    {
        unsigned int count = 0u;
        char (*const folders)[PATH_MAX_LEN] = toolchains_path_allocated(&count, g_servers_launch_owner);
        EMBED_CALL(toolchains_json.find, ToolchainsJsonCfg, .json = &manifest_json, .tool = tool,
                   .path_callback = (const char (*)[PATH_MAX_LEN])folders, .count = count, .found = &launching->found);
        g_platform_guard->buf_release(folders, g_servers_launch_owner);
    }
    g_platform_guard->buf_release(manifest_json.node, mmgr_owner_of_buf(platform_pool_series(), manifest_json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&manifest_json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    if (launching == NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "servers-launch.not-enough-memory-start",
                                               .out = err_msg,
                                               .names = (const char *const[]){"program"},
                                               .values = (const char *const[]){args->spec_read->program},
                                               .count = 1u});
        return NULL;
    }
    char program[PATH_MAX_LEN];
    const char *const names[1] = {args->spec_read->program};
    if ((launching->found.folder[0] == '\0') ||
        !EMBED_CALL(toolchains_dir.program_in, ToolchainsDirCfg, .dir = launching->found.folder, .names = names,
                    .count = 1u, .path = program))
    {
        command_line_message_put(
            &(MessageCfg){.id = "servers-launch.not-found-use-file",
                          .out = err_msg,
                          .names = (const char *const[]){"program", "name"},
                          .values = (const char *const[]){args->spec_read->program, args->spec_read->name},
                          .count = 2u});
        g_platform_guard->buf_release(launching, g_servers_launch_owner);
        return NULL;
    }
    PlatformText options;
    platform_text_begun(&options, CLI_SERVERS_OPTIONS_CAPACITY, platform_place_g_servers_launch_owner,
                        PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(launch_options, ServersLaunchCtx, .root = root, .spec = args->spec_read, .out = &options.line);
    Words *const words = &launching->words;
    words->count = 0u;
    words->used = 0u;
    words->full = 0;
    for (unsigned int at = 0u; at < args->spec_read->args; at += 1u)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
                   .word_text = args->spec_read->arg[at]);
    }
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = launching->path,
               .size = sizeof(launching->path));
    const VsEnvironment *vs = NULL;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->spec_read->program, .other = "clangd", .cap = POOL_BYTES}))
    {
        (void)EMBED_CALL(cli_compile_db_root_database.refresh, CliCompileDbRootDatabaseCfg, .root = root,
                         .database = &launching->database);
        EMBED_CALL(cli_compile_db_database.words, CliCompileDbDatabaseCfg, .database_read = &launching->database,
                   .words = words);
        vs = launching->database.msvc ? compile_db_vs_environment() : NULL;
    }
    // the folders of the server's box in toolchains.json, beside the box's own. The box borrows the paths of the spec
    const ServerSpec *const spec = args->spec_read;
    for (unsigned int at = 0u; at < BOX_MORE; at += 1u)
    {
        launching->box_read[at] = spec->box_read[at];
        launching->box_write[at] = spec->box_write[at];
        launching->box_run[at] = spec->box_run[at];
    }
    launching->more = (PlatformBox){.reads = launching->box_read,
                                    .read_count = spec->box_reads,
                                    .writes = launching->box_write,
                                    .write_count = spec->box_writes,
                                    .runs = launching->box_run,
                                    .run_count = spec->box_runs};
    VerbaLinea built = {launching->built, sizeof(launching->built), 0ULL};
    mmgr_line_put(&built, root);
    mmgr_line_put(&built, "/build/");
    mmgr_line_put(&built, spec->tool);
    const int built_whole = mmgr_line_finish(&built) != 0ULL;
    const unsigned int builds = (spec->build_setting[0] != '\0') ? 1u : 0u;
    // The settings of the server's environment, in a cell of their count. They are the PATH and Visual Studio's where
    // one is cl. Then comes the folder of its builds, where its box names a setting for it
    const unsigned int max = 1u + ((vs != NULL) ? vs->count : 0u) + builds;
    PlatformSetting *const setting =
        g_platform_guard->temporary_buf_alloc(max * sizeof(*setting), g_servers_launch_owner);
    char *vs_path = NULL;
    unsigned int settings = (setting != NULL) ? 1u : 0u;
    const unsigned int vs_settings = ((setting != NULL) && (vs != NULL)) ? vs->count : 0u;
    if (setting != NULL)
    {
        setting[0] = (PlatformSetting){"PATH", launching->path};
    }
    for (unsigned int at = 0u; at < vs_settings; at += 1u)
    {
        char upper[8] = {0};
        const unsigned long long named = cellul.len(&(CatenaFinitaCfg){.src = vs->name[at], .cap = POOL_BYTES});
        const unsigned long long copied = (named < 7ULL) ? named : 7ULL;
        memor.cpy(&(MemoriaCfg){.dst = upper, .src = vs->name[at], .bytes = (embed_word)copied});
        EMBED_CALL(text_size_from.raise, TextSizeFromCfg, .text_out = upper, .size = copied);
        if ((cellul.len(&(CatenaFinitaCfg){.src = vs->name[at], .cap = POOL_BYTES}) == 4u) &&
            (cellul.eq(&(CatenaFinitaCfg){.src = upper, .other = "PATH", .cap = POOL_BYTES})))
        {
            // Visual Studio's PATH before the one every step runs with, in a cell of the two and the mark between
            const unsigned long long joined_size =
                cellul.len(&(CatenaFinitaCfg){.src = vs->value[at], .cap = POOL_BYTES}) +
                cellul.len(&(CatenaFinitaCfg){.src = launching->path, .cap = POOL_BYTES}) + 2ULL;
            g_platform_guard->buf_release(vs_path, g_servers_launch_owner);
            vs_path = g_platform_guard->temporary_buf_alloc(joined_size, g_servers_launch_owner);
            VerbaLinea joined = mmgr_line_over(vs_path, joined_size);
            mmgr_line_put(&joined, vs->value[at]);
            mmgr_line_ch(&joined, system_facts()->list_separator);
            mmgr_line_put(&joined, launching->path);
            setting[0].value = (mmgr_line_finish(&joined) != 0ULL) ? vs_path : launching->path;
            continue;
        }
        setting[settings] = (PlatformSetting){vs->name[at], vs->value[at]};
        settings += 1u;
    }
    if ((setting != NULL) && (builds != 0u))
    {
        setting[settings] = (PlatformSetting){spec->build_setting, launching->built};
        settings += 1u;
    }
    // the next sink's place taken by one atomic add, so that two launches at once take two places
    ServersSink *const server_sink = &s_server_sinks[EMBED_ATOMIC_ADD_32(&s_server_sink_next, 1u) % 64u];
    *server_sink = *args->sink;
    char why[1024];
    VerbaLinea reason = {why, sizeof(why), 0ULL};
    const int boxed = spec->box_whole && built_whole;
    const int met = boxed && (setting != NULL) && mmgr_line_ok(&options.line);
    if (!boxed)
    {
        mmgr_line_put(&reason, command_line_message("servers-launch.box-too-large"));
    }
    else if (!met)
    {
        mmgr_line_put(&reason, command_line_message("servers-launch.cells-cannot-meet-options"));
    }
    Lsp *const server =
        met ? EMBED_CALL(lsp_err_msg.start, LspErrMsgCfg, .program = program, .request = words->word_text,
                         .count = words->count, .root = root, .options = options.cell,
                         .length = platform_text_size(&options), .settings = setting, .setting_count = settings,
                         .recv = servers_recv, .context = server_sink, .overseen = args->spec_read->tool,
                         .methods = s_servers_methods, .method_count = SERVERS_METHODS, .more = &launching->more,
                         .err_msg = &reason)
            : NULL;
    g_platform_guard->buf_release(vs_path, g_servers_launch_owner);
    g_platform_guard->buf_release(setting, g_servers_launch_owner);
    platform_text_ended(&options);
    g_platform_guard->buf_release(launching, g_servers_launch_owner);
    if (server == NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "servers-launch.did-not-start",
                                               .out = err_msg,
                                               .names = (const char *const[]){"program"},
                                               .values = (const char *const[]){args->spec_read->program},
                                               .count = 1u});
        if (args->spec_read->setup[0] != '\0')
        {
            mmgr_line_put(err_msg, " (");
            mmgr_line_put_n(err_msg, why, reason.at);
            command_line_message_put(&(MessageCfg){.id = "servers-launch.installs",
                                                   .out = err_msg,
                                                   .names = (const char *const[]){"setup"},
                                                   .values = (const char *const[]){args->spec_read->setup},
                                                   .count = 1u});
        }
        else
        {
            mmgr_line_put(err_msg, ": ");
            mmgr_line_put_n(err_msg, why, reason.at);
        }
    }
    return server;
}

// The running servers, each with its toolchain's id, its program's name, its process and the files
// that it has open. Also the toolchains whose servers serve a language. Then servers stopped with no wait, each told to
// end on a thread of the servers'. Or every one stopped and waited on as the app closes.
//
// As another tree opens, the call lets go of every server and of what it stored of the tree. It tells each server that
// its settings changed, for it to request them again. A server taken out of the running ones takes the toolchains that
// failed with it. Thus one requested after this starts afresh

// A server to stop
typedef struct
{
    Lsp *server;
} CliServersStopping;

// a server stopped and its reference given back, on a thread of the servers'
static void running_stop(const ServersJobCfg *args)
{
    CliServersStopping stopping = {NULL};
    memor.cpy(&(MemoriaCfg){.dst = &stopping,
                            .src = args->job,
                            .bytes = (sizeof(stopping) <= args->size) ? sizeof(stopping) : (embed_word)args->size});
    EMBED_CALL(lsp_context.stop, LspContextCfg, .lsp = stopping.server);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = stopping.server);
}

void servers_stop_later(const ServersPathLspCtx *args)
{
    const CliServersStopping stopping = {args->lsp};
    if (!EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = running_stop, .job = &stopping,
                    .size = sizeof(stopping)))
    {
        EMBED_CALL(running_stop, ServersJobCfg, .job = &stopping, .size = sizeof(stopping));
    }
}

static unsigned int servers_running_taken(Lsp **taken)
{
    unsigned int count = 0u;
    s_servers.failed = 0u;
    s_servers.restarted = 0u;
    for (unsigned int at = 0u; at < SERVERS_MAX; at += 1u)
    {
        if (s_servers.running[at].used)
        {
            s_servers.running[at].used = 0;
            taken[count] = s_servers.running[at].lsp;
            count += 1u;
        }
    }
    return count;
}

// The servers taken out of their places: each server, and their count
typedef struct
{
    Lsp *taken[SERVERS_MAX];
    unsigned int count;
} CliServersTaken;

// every running server taken out of its place, as a job of the servers' table
static void running_taken_job(void *context)
{
    // Explicit cast reads the context as the servers taken
    CliServersTaken *const servers = (CliServersTaken *)context;
    servers->count = servers_running_taken(servers->taken);
}

static unsigned int cli_servers_list_run(const ServersCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < SERVERS_MAX) && (count < args->capacity); at += 1u)
    {
        const ServerRunning *const one = &s_servers.running[at];
        if (!one->used)
        {
            continue;
        }
        const char *const program = (one->spec.program[0] != '\0') ? one->spec.program : one->spec.tool;
        VerbaLinea tool = {args->servers[count].tool, NAME_MAX_LEN, 0ULL};
        mmgr_line_put(&tool, one->spec.tool);
        (void)mmgr_line_finish(&tool);
        VerbaLinea named = {args->servers[count].program, NAME_MAX_LEN, 0ULL};
        mmgr_line_put(&named, program);
        (void)mmgr_line_finish(&named);
        // a process id fits the 32 bits the system gives it
        args->servers[count].pid = (unsigned int)EMBED_CALL(lsp_size_type.pid, LspSizeTypeCfg, .lsp_read = one->lsp);
        count += 1u;
    }
    return count;
}

// One call of servers_list as a job of the servers_table: its arguments, and its result as the job ends
typedef struct
{
    const ServersCfg *args;
    unsigned int result;
} CliServersTableJobServersList;

// the job of servers_list, run by the thread that holds the claim of the servers_table
static void cli_servers_list_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliServersTableJobServersList *const call = (CliServersTableJobServersList *)context;
    call->result = cli_servers_list_run(call->args);
}

unsigned int servers_list(const ServersCfg *args)
{
    CliServersTableJobServersList call = {args, 0};
    servers_table_run(cli_servers_list_job, &call);
    return call.result;
}

unsigned int servers_tools_for(const ServersCapacityCfg *args)
{
    ServerSpec spec_read;
    unsigned int found = 0u;
    for (unsigned int at = 0u; (at < args->count) && (found < args->capacity); at += 1u)
    {
        if (EMBED_CALL(servers_language_internal.spec_for, ServersLanguageCtx, .language = args->languages[at],
                       .spec = &spec_read))
        {
            VerbaLinea tool = {args->tools[found], NAME_MAX_LEN, 0ULL};
            mmgr_line_put(&tool, spec_read.tool);
            (void)mmgr_line_finish(&tool);
            found += 1u;
        }
    }
    return found;
}

void servers_stop_all(void)
{
    // the servers taken out in a job, and each stopped after it
    CliServersTaken servers = {{NULL}, 0u};
    servers_table_run(running_taken_job, &servers);
    const unsigned int reserved = servers.count;
    for (unsigned int at = 0u; at < reserved; at += 1u)
    {
        EMBED_CALL(lsp_context.stop, LspContextCfg, .lsp = servers.taken[at]);
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = servers.taken[at]);
    }
}

// The servers that no file of a list has open, as the call takes them out of their places. It holds the files and
// their count. Then it holds the servers that the call took and their count
typedef struct
{
    const char *const *paths;
    unsigned int paths_count;
    CliServersTaken servers;
} CliServersIdle;

// each running server that has none of the files open, taken out of its place, as a job of the servers' table
static void running_idle_job(void *context)
{
    // Explicit cast reads the context as the servers to take
    CliServersIdle *const idle = (CliServersIdle *)context;
    for (unsigned int at = 0u; at < SERVERS_MAX; at += 1u)
    {
        ServerRunning *const one = &s_servers.running[at];
        int needed = !one->used || one->starting;
        for (unsigned int file = 0u; !needed && (file < idle->paths_count); file += 1u)
        {
            needed = EMBED_CALL(lsp_path_out.has, LspPathOutCfg, .lsp = one->lsp, .path = idle->paths[file]);
        }
        if (!needed)
        {
            one->used = 0;
            idle->servers.taken[idle->servers.count] = one->lsp;
            idle->servers.count += 1u;
        }
    }
}

unsigned int servers_stop_idle(const ServersPathsCfg *args)
{
    // the servers taken out in a job, and each stopped on a thread of the servers' after it
    CliServersIdle idle = {args->paths, args->count, {{NULL}, 0u}};
    servers_table_run(running_idle_job, &idle);
    for (unsigned int at = 0u; at < idle.servers.count; at += 1u)
    {
        EMBED_CALL(servers_path_lsp_internal.stop_later, ServersPathLspCtx, .lsp = idle.servers.taken[at]);
    }
    return idle.servers.count;
}

void servers_let_go(void)
{
    servers_check_let_go();
    EMBED_CALL(servers_store_cleared, KeyedNameCfg, .keyed_out = &s_servers_published);
    EMBED_CALL(servers_store_cleared, KeyedNameCfg, .keyed_out = &s_servers_texts);
    EMBED_CALL(servers_store_cleared, KeyedNameCfg, .keyed_out = &s_servers_parses);
    // the servers taken out in a job, and each stopped after it
    CliServersTaken servers = {{NULL}, 0u};
    servers_table_run(running_taken_job, &servers);
    const unsigned int reserved = servers.count;
    for (unsigned int at = 0u; at < reserved; at += 1u)
    {
        EMBED_CALL(servers_path_lsp_internal.stop_later, ServersPathLspCtx, .lsp = servers.taken[at]);
    }
}

// What a server sends unprompted, and the answer where it requests. The call stores a file's
// diagnostics and passes them on, a sliced file's moved to its own lines first. It skips them where they come empty for
// a file that the tree's check lets go. It skips them too where they are of a slice that it got before its last. It
// also skips them where they
// are a window's of a file that the check gathers them for.
//
// It passes on an edit that the server requests, and marks it to make. It leaves each setting that the server requests
// to its own default but Python's. Also its hints and its tokens, requested again.
//
// Python's settings name the tree's environment's Python, where the tree has one. As its analysis, they name the
// folders that the tree's scripts put on `sys.path` as they run, for the call to find their imports. Pyright requests
// the analysis within `python`, and other servers for `python.analysis` alone. A setting that the analysis leaves out
// counts as off, and the call gives the ones on by default

// the max folders that the analysis gets
#define CLI_SERVERS_EXTRA_PATHS 256u

typedef struct
{
    const char *text;
    unsigned long long length;
    const ServersSink *sink;
    const char *params;
    unsigned long long size;
    const Json *json;
    unsigned int item;
    VerbaLinea *answer;
} ServersRecvCtx;
// whether `length` bytes of JSON contain an array with no items
EMBED_INLINE int recv_empty_array(const ServersRecvCtx *args)
{
    const char *text = args->text;
    unsigned long long at =
        EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = text, .size = args->length);
    if ((at == args->length) || (text[at] != '['))
    {
        return 0;
    }
    at += 1ULL;
    at += EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = text + at, .size = args->length - at);
    return (at < args->length) && (text[at] == ']');
}

// a file's diagnostics stored, by its key with its URI, and passed on whole
EMBED_INLINE void recv_diagnostics(const ServersRecvCtx *args)
{
    const ServersSink *sink = args->sink;
    const char *params = args->params;
    unsigned long long size = args->size;
    unsigned long long uri_at = 0ULL;
    unsigned long long uri_length = 0ULL;
    unsigned long long all_at = 0ULL;
    unsigned long long all_length = 0ULL;
    char uri[PATH_MAX_LEN];
    if (!EMBED_CALL(lsp_body.member, LspBodyCfg, .body = params, .size_value = size, .name = "uri", .start = &uri_at,
                    .length_pointer = &uri_length) ||
        !EMBED_CALL(lsp_body.member, LspBodyCfg, .body = params, .size_value = size, .name = "diagnostics",
                    .start = &all_at, .length_pointer = &all_length) ||
        !EMBED_CALL(lsp_capacity.string, LspCapacityCfg, .text = params + uri_at, .length = uri_length,
                    .out_capacity = uri, .capacity = sizeof(uri)))
    {
        return;
    }
    const char *all = params + all_at;
    const unsigned long long lead =
        EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = all, .size = all_length);
    if ((lead == all_length) || (all[lead] != '['))
    {
        return;
    }
    // a sliced file's diagnostics are of its slice, and are on the file's own lines once moved there
    const unsigned long long uri_size = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES});
    char path[PATH_MAX_LEN];
    const int sliced =
        EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = uri, .length = uri_size, .path_out = path) &&
        EMBED_CALL(servers_path_lsp_internal.slice, ServersPathLspCtx, .path = path);
    char *const mapped = sliced ? EMBED_CALL(servers_path_size_internal.slice_diagnostics, ServersPathSizeCtx,
                                             .path = path, .params_text = params, .params_size = size, .all = all,
                                             .size = all_length, .mapped_size = &all_length, .owner = g_servers_owner)
                                : NULL;
    if (sliced && (mapped == NULL))
    {
        return;
    }
    all = sliced ? mapped : all;
    char key[PATH_MAX_LEN];
    EMBED_CALL(lsp_length.key_get, LspLengthCfg, .uri = uri, .length = uri_size, .key = key);
    if ((EMBED_CALL(recv_empty_array, ServersRecvCtx, .text = all, .length = all_length) &&
         EMBED_CALL(servers_key_checker_internal.letting_go, ServersKeyCheckerCtx, .key = key)) ||
        EMBED_CALL(servers_size_key_internal.gather, ServersSizeKeyCtx, .key = key, .all = all, .size = all_length))
    {
        g_platform_guard->buf_release(mapped, g_servers_owner);
        return;
    }
    EMBED_CALL(servers_key_checker_internal.wake, ServersKeyCheckerCtx, .key = key);
    (void)EMBED_CALL(servers_store_put, KeyedKeyAdjacentCfg, .keyed_out = &s_servers_published, .key = key,
                     .adjacent_value = uri, .text = all, .size_value = all_length);
    g_platform_guard->buf_release(mapped, g_servers_owner);
    EMBED_CALL(servers_sink_key_internal.emit_file, ServersSinkKeyCtx, .key = key, .uri = uri, .sink = sink);
}

// an edit the server requests passed on as each file's edits
EMBED_INLINE void recv_edit(const ServersRecvCtx *args)
{
    // what the call receives, read into a tree of this call
    ServersReadState read_state_record;
    memor.set(&(MemoriaCfg){.dst = &read_state_record, .val = 0, .bytes = sizeof(read_state_record)});
    ServersReadState *const read_state_read = &read_state_record;
    unsigned long long size = args->size;
    EMBED_CALL(servers_read_state_answer_internal.read_state_begin, ServersReadStateAnswerCtx,
               .read_state = read_state_read);
    const unsigned int root = EMBED_CALL(servers_read_state_internal.read, ServersReadStateCtx,
                                         .read_state = read_state_read, .text = args->params, .size = size);
    PlatformText edits;
    platform_text_begun(&edits, SERVERS_ANSWER, platform_place_g_servers_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(servers_json_tree_out_internal.workspace_edit_get, ServersJsonTreeOutCtx, .json = &read_state_read->json,
               .edit = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &read_state_read->json,
                                  .object = root, .name = "edit"),
               .tree = args->sink->tree, .out = &edits.line);
    if (mmgr_line_ok(&edits.line) && (args->sink->emit != NULL))
    {
        EMBED_CALL(args->sink->emit, EachEventJsonSizeCfg, .context = args->sink->context, .event = "lsp-edits",
                   .json = edits.cell, .size = platform_text_size(&edits));
    }
    platform_text_ended(&edits);
    g_platform_guard->buf_release(read_state_read->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), read_state_read->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&read_state_read->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

// One folder of the analysis written: where the call writes it, and whether it wrote one
typedef struct
{
    VerbaLinea *answer;
    int written;
} CliRecvPaths;

// a folder the tree's scripts put on `sys.path` written as a JSON string after those written
static void recv_path(const EachPathCfg *args)
{
    CliRecvPaths *const paths = args->context;
    mmgr_line_put(paths->answer, paths->written ? "," : "");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = paths->answer,
               .text_bytes = (const unsigned char *)args->path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}));
    paths->written = 1;
}

// Python's analysis for the item `item` requests of: the folders the scripts of its tree put on `sys.path`
EMBED_INLINE void recv_analysis(const ServersRecvCtx *args)
{
    const Json *json = args->json;
    unsigned long long length = 0ULL;
    const char *const scope =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->item, .name = "scopeUri"),
                   .length_pointer = &length);
    char root[PATH_MAX_LEN];
    mmgr_line_put(args->answer, "{\"autoImportCompletions\":true,\"autoSearchPaths\":true,\"extraPaths\":[");
    CliRecvPaths paths = {args->answer, 0};
    if ((scope != NULL) &&
        EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = scope, .length = length, .path_out = root))
    {
        (void)EMBED_CALL(cli_python_paths_table.python_paths, CliPythonPathsCfg, .root = root,
                         .max = CLI_SERVERS_EXTRA_PATHS, .each = recv_path, .context = &paths);
    }
    mmgr_line_put(args->answer, "],\"useLibraryCodeForTypes\":true}");
}

// each setting the server requests: Python's and its analysis given, every other left to its own default
EMBED_INLINE void recv_configuration(const ServersRecvCtx *args)
{
    // what the call receives, read into a tree of this call
    ServersReadState read_state_record;
    memor.set(&(MemoriaCfg){.dst = &read_state_record, .val = 0, .bytes = sizeof(read_state_record)});
    ServersReadState *const read_state_read = &read_state_record;
    unsigned long long size = args->size;
    EMBED_CALL(servers_read_state_answer_internal.read_state_begin, ServersReadStateAnswerCtx,
               .read_state = read_state_read);
    const Json *const json = &read_state_read->json;
    const unsigned int items =
        EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                   .object = EMBED_CALL(servers_read_state_internal.read, ServersReadStateCtx,
                                        .read_state = read_state_read, .text = args->params, .size = size),
                   .name = "items");
    TreeEnvironment environment_read;
    const int python = EMBED_CALL(toolchains_table.environment, ToolchainsCfg, .environment_out = &environment_read) &&
                       environment_read.has_python;
    mmgr_line_ch(args->answer, '[');
    int first = 1;
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = items, .type = CFG_JSON_ARRAY)
                                 ? json->node[items].first
                                 : JSON_NONE;
         item != JSON_NONE; item = json->node[item].next)
    {
        mmgr_line_put(args->answer, first ? "" : ",");
        first = 0;
        unsigned long long length = 0ULL;
        const char *const section =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = item, .name = "section"),
                       .length_pointer = &length);
        if ((section != NULL) && (length == 6ULL) &&
            (memor.cmp(&(MemoriaCfg){.src = section, .other = "python", .bytes = 6u}) == 0))
        {
            mmgr_line_put(args->answer, "{\"analysis\":");
            EMBED_CALL(recv_analysis, ServersRecvCtx, .json = json, .item = item, .answer = args->answer);
            if (python)
            {
                mmgr_line_put(args->answer, ",\"defaultInterpreterPath\":");
                EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->answer,
                           .text_bytes = (const unsigned char *)environment_read.python,
                           .length = cellul.len(&(CatenaFinitaCfg){.src = environment_read.python, .cap = POOL_BYTES}));
                mmgr_line_put(args->answer, ",\"pythonPath\":");
                EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->answer,
                           .text_bytes = (const unsigned char *)environment_read.python,
                           .length = cellul.len(&(CatenaFinitaCfg){.src = environment_read.python, .cap = POOL_BYTES}));
            }
            mmgr_line_ch(args->answer, '}');
        }
        else if ((section != NULL) && (length == 15ULL) &&
                 (memor.cmp(&(MemoriaCfg){.src = section, .other = "python.analysis", .bytes = 15u}) == 0))
        {
            EMBED_CALL(recv_analysis, ServersRecvCtx, .json = json, .item = item, .answer = args->answer);
        }
        else
        {
            mmgr_line_put(args->answer, "null");
        }
    }
    mmgr_line_ch(args->answer, ']');
    g_platform_guard->buf_release(read_state_read->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), read_state_read->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&read_state_read->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

static void servers_recv(const LspRecvCfg *args)
{
    const char *params = args->params;
    unsigned long long size = args->size;
    VerbaLinea *answer = args->answer;
    const ServersSink *const sink = args->context;
    if (cellul.eq(
            &(CatenaFinitaCfg){.src = args->method, .other = "textDocument/publishDiagnostics", .cap = POOL_BYTES}))
    {
        EMBED_CALL(recv_diagnostics, ServersRecvCtx, .sink = sink, .params = params, .size = size);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->method, .other = "workspace/applyEdit", .cap = POOL_BYTES}))
    {
        EMBED_CALL(recv_edit, ServersRecvCtx, .sink = sink, .params = params, .size = size);
        mmgr_line_put(answer, "{\"applied\":true}");
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->method, .other = "workspace/configuration", .cap = POOL_BYTES}))
    {
        EMBED_CALL(recv_configuration, ServersRecvCtx, .params = params, .size = size, .answer = answer);
    }
    else if ((cellul.eq(
                 &(CatenaFinitaCfg){.src = args->method, .other = "workspace/inlayHint/refresh", .cap = POOL_BYTES})) &&
             (sink->emit != NULL))
    {
        EMBED_CALL(sink->emit, EachEventJsonSizeCfg, .context = sink->context, .event = "lsp-hints", .json = "null",
                   .size = 4ULL);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){
                 .src = args->method, .other = "workspace/semanticTokens/refresh", .cap = POOL_BYTES}))
    {
        servers_forget_tokens();
        if (sink->emit != NULL)
        {
            EMBED_CALL(sink->emit, EachEventJsonSizeCfg, .context = sink->context, .event = "lsp-parse", .json = "null",
                       .size = 4ULL);
        }
    }
}

// The files that the editor has open. As a file opens, the code passes it to its language's server
// and to the plugins' servers of its language. It passes its text to the checkers, then each new text. As the editor
// closes the file, the code lets it go, and orior's own read reads it again as the disk stores it. Where the tree's
// check is on, the code checks a closed file as the disk stores it before its server lets it go.
//
// A file that the check has open is the editor's once it opens. A file that its server has open already gets the
// diagnostics that it last gave. A server whose spec slices gets the tree's slice for the view in place of each text
// (servers_slice.c)

// the bytes of a stored text that the code reads at a time as it puts it on a line
#define SERVERS_FILES_WINDOW 1024u

// the files closed, one at a time, each read where it lies on the disk as the editor closes it

typedef struct
{
    const char *path;
    const char *text;
    unsigned long long size;
    char *root;
    ServersSink *sink;
} ServersFilesCtx;
// the text of `path` stored as the editor has it, by its key with its path
EMBED_INLINE void files_text_store(const ServersFilesCtx *args)
{
    const char *path = args->path;
    const char *text = args->text;
    unsigned long long size = args->size;
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = path, .key_out = key);
    (void)EMBED_CALL(servers_store_put, KeyedKeyAdjacentCfg, .keyed_out = &s_servers_texts, .key = key,
                     .adjacent_value = path, .text = text, .size_value = size);
}

// the tree that the checkers check and where their reports go, where a file opened. 1, or 0 where none did
EMBED_INLINE int files_checked_sink(const ServersFilesCtx *args)
{
    ServersSink *sink = args->sink;
    ServersTree tree;
    servers_tree_read(&tree);
    const int has = tree.has_sink && (tree.checked_root[0] != '\0');
    if (has)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->root, .src = tree.checked_root, .bytes = PATH_MAX_LEN});
        *sink = tree.sink;
    }
    return has;
}

// What one call of servers_open works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    ServerSpec spec;
} CliServersOpenCell;

// servers_open, working in `cell`
static int cli_servers_open_with(const ServersRootCfg *args, CliServersOpenCell *cell)
{
    const char *path = args->path;
    const char *text = args->text;
    const ServersSink *sink = args->sink;
    VerbaLinea *err_msg = args->err_msg;
    EMBED_CALL(files_text_store, ServersFilesCtx, .path = path, .text = text, .size = args->size);
    servers_tree_checked(args->root, sink);
    EMBED_CALL(servers_path_size_root_sink_internal.run_checkers, ServersPathSizeRootSinkCtx, .root = args->root,
               .path = path, .text = text, .size = args->size, .disk = 1, .sink = sink);
    EMBED_CALL(servers_path_size_root_sink_internal.check_own, ServersPathSizeRootSinkCtx, .root = args->root,
               .path = path, .text = text, .size = args->size, .sink = sink);
    const int plugged = EMBED_CALL(servers_path_size_language_internal.plugins_open, ServersPathSizeLanguageCtx,
                                   .path = path, .language = args->language, .text = text, .size = args->size);
    const unsigned long long before = err_msg->at;
    Lsp *const server = EMBED_CALL(servers_language_internal.server, ServersLanguageCtx, .root = args->root,
                                   .language = args->language, .sink = sink, .spec = &cell->spec, .err_msg = err_msg);
    if (server == NULL)
    {
        // a file a plugin's server took is the editor's to report of its changes and its closing, its language's own
        // server or none
        if ((err_msg->at > before) && !plugged)
        {
            return 0;
        }
        *args->served = plugged;
        return 1;
    }
    char id[NAME_MAX_LEN];
    EMBED_CALL(servers_path_language_internal.id_get, ServersPathLanguageCtx, .spec_read = &cell->spec, .path = path,
               .language = args->language, .id_out = id);
    // a file that the check has open is the editor's from here, and the code gets its clear as it closes. One that the
    // check gives in slices is the editor's to slice for its view. The code passes its diagnostics on as they come
    char uri[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = path, .uri_out = uri);
    EMBED_CALL(lsp_length.key_get, LspLengthCfg, .uri = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .key = key);
    const int check_had = EMBED_CALL(servers_uri_internal.check_open, ServersUriCtx, .uri = uri);
    EMBED_CALL(servers_uri_internal.check_open_set, ServersUriCtx, .uri = uri, .open = 0);
    EMBED_CALL(servers_key_checker_internal.let_go_clear, ServersKeyCheckerCtx, .key = key);
    EMBED_CALL(servers_key_checker_internal.gathering_end, ServersKeyCheckerCtx, .key = key);
    if (check_had)
    {
        EMBED_CALL(servers_path_lsp_internal.slice_close, ServersPathLspCtx, .path = path);
    }
    int done = 0;
    if (EMBED_CALL(lsp_path_out.has, LspPathOutCfg, .lsp = server, .path = path))
    {
        done = cell->spec.slices ? EMBED_CALL(servers_path_size_root_internal.slice_send, ServersPathSizeRootCtx,
                                              .server = server, .root = args->root, .path = path, .id = NULL,
                                              .text = text, .size = args->size, .err_msg = err_msg)
                                 : EMBED_CALL(lsp_err_msg_text.change, LspErrMsgTextCfg, .lsp = server, .path = path,
                                              .text = text, .length = args->size, .err_msg = err_msg);
        // a tab opened again on a file the server has open receives the diagnostics it last gave
        if (done)
        {
            EMBED_CALL(servers_sink_key_internal.emit_file, ServersSinkKeyCtx, .key = key, .uri = uri, .sink = sink);
        }
    }
    else
    {
        done = cell->spec.slices
                   ? EMBED_CALL(servers_path_size_root_internal.slice_send, ServersPathSizeRootCtx, .server = server,
                                .root = args->root, .path = path, .id = id, .text = text, .size = args->size,
                                .err_msg = err_msg)
                   : EMBED_CALL(lsp_err_msg_text.open, LspErrMsgTextCfg, .lsp = server, .path = path, .language_id = id,
                                .text = text, .length = args->size, .err_msg = err_msg);
    }
    // the code opens a file that it gave its server as a slice again, as its language, in the server started after one
    // let go
    if (done && cell->spec.slices)
    {
        EMBED_CALL(servers_path_language_internal.language_note, ServersPathLanguageCtx, .path = path,
                   .language = args->language);
    }
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
    *args->served = done;
    return done;
}

int servers_open(const ServersRootCfg *args)
{
    CliServersOpenCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_servers_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_servers_open_with(args, cell);
    g_platform_guard->buf_release(cell, g_servers_owner);
    return done;
}

// What one call of servers_change works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    ServersSink sink;
} CliServersChangeCell;

// servers_change, working in `cell`
static int cli_servers_change_with(const ServersRootCfg *args, CliServersChangeCell *cell)
{
    const char *path = args->path;
    const char *text = args->text;
    VerbaLinea *err_msg = args->err_msg;
    EMBED_CALL(files_text_store, ServersFilesCtx, .path = path, .text = text, .size = args->size);
    char root[PATH_MAX_LEN];
    if (EMBED_CALL(files_checked_sink, ServersFilesCtx, .root = root, .sink = &cell->sink))
    {
        EMBED_CALL(servers_path_size_root_sink_internal.run_checkers, ServersPathSizeRootSinkCtx, .root = root,
                   .path = path, .text = text, .size = args->size, .disk = 0, .sink = &cell->sink);
        EMBED_CALL(servers_path_size_root_sink_internal.check_own, ServersPathSizeRootSinkCtx, .root = root,
                   .path = path, .text = text, .size = args->size, .sink = &cell->sink);
    }
    EMBED_CALL(servers_path_size_language_internal.plugins_change, ServersPathSizeLanguageCtx, .path = path,
               .text = text, .size = args->size);
    Lsp *const server = EMBED_CALL(servers_path_lsp_internal.owner_start, ServersPathLspCtx, .path = path);
    const int done =
        (server == NULL) ||
        (EMBED_CALL(servers_path_lsp_internal.slice, ServersPathLspCtx, .path = path)
             ? EMBED_CALL(servers_path_size_root_internal.slice_send, ServersPathSizeRootCtx, .server = server,
                          .root = NULL, .path = path, .id = NULL, .text = text, .size = args->size, .err_msg = err_msg)
             : EMBED_CALL(lsp_err_msg_text.change, LspErrMsgTextCfg, .lsp = server, .path = path, .text = text,
                          .length = args->size, .err_msg = err_msg));
    if (server != NULL)
    {
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
    }
    return done;
}

int servers_change(const ServersRootCfg *args)
{
    CliServersChangeCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_servers_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_servers_change_with(args, cell);
    g_platform_guard->buf_release(cell, g_servers_owner);
    return done;
}

// What one call of servers_close works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    ServersSink sink;
} CliServersCloseCell;

// servers_close, working in `cell`
static int cli_servers_close_with(const ServersPathOutErrMsgFromToCfg *args, CliServersCloseCell *cell)
{
    const char *path = args->path;
    VerbaLinea *err_msg = args->err_msg;
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = path, .key_out = key);
    EMBED_CALL(servers_store_removed, KeyedKeyAdjacentCfg, .keyed_out = &s_servers_texts, .key = key);
    EMBED_CALL(servers_store_removed, KeyedKeyAdjacentCfg, .keyed_out = &s_servers_parses, .key = key);
    unsigned long long read = 0ULL;
    const unsigned char *const mapped = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                   .size_pointer = &read, .owner = g_servers_owner);
    const char *const disk = (const char *)mapped;
    const int integer =
        (mapped != NULL) && EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = disk, .size = read);
    char root[PATH_MAX_LEN];
    if (integer && EMBED_CALL(files_checked_sink, ServersFilesCtx, .root = root, .sink = &cell->sink))
    {
        EMBED_CALL(servers_path_size_root_sink_internal.check_own, ServersPathSizeRootSinkCtx, .root = root,
                   .path = path, .text = disk, .size = read, .sink = &cell->sink);
    }
    g_platform_guard->buf_release((void *)(embed_word)mapped, g_servers_owner);
    EMBED_CALL(servers_path_lsp_internal.plugins_close, ServersPathLspCtx, .path = path);
    // a file that the editor closes is the check's to give its server, in slices of the disk's text where it slices.
    // The code does not start a server that let go again to close it
    EMBED_CALL(servers_path_lsp_internal.slice_close, ServersPathLspCtx, .path = path);
    EMBED_CALL(servers_path_lsp_internal.language_forgotten, ServersPathLspCtx, .path = path);
    Lsp *const server = EMBED_CALL(servers_path_lsp_internal.owner_get, ServersPathLspCtx, .path = path);
    if (server == NULL)
    {
        return 1;
    }
    const int done =
        EMBED_CALL(servers_path_lsp_internal.check_allocs, ServersPathLspCtx, .path = path, .lsp = server) ||
        EMBED_CALL(lsp_err_msg_text.close, LspErrMsgTextCfg, .lsp = server, .path = path, .err_msg = err_msg);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
    return done;
}

int servers_close(const ServersPathOutErrMsgFromToCfg *args)
{
    CliServersCloseCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_servers_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = cli_servers_close_with(args, cell);
    g_platform_guard->buf_release(cell, g_servers_owner);
    return done;
}

static int cli_servers_text_get_run(const ServersPathOutErrMsgFromToCfg *args)
{
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = args->path, .key_out = key);
    const unsigned int place =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_servers_texts, .key = key);
    if (place == KEYED_NONE)
    {
        return 0;
    }
    // the text put on the line out of its cell, a window at a time
    KeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_servers_texts.page[place / KEYED_PAGE],
                            .offset = (embed_word)(place % KEYED_PAGE) * sizeof(one),
                            .dst = &one,
                            .bytes = sizeof(one)});
    for (unsigned long long at = 0ULL; at < one.text_size;)
    {
        char window[SERVERS_FILES_WINDOW];
        const unsigned long long left = one.text_size - at;
        const unsigned long long bytes = (left < sizeof(window)) ? left : sizeof(window);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = one.cell, .offset = (embed_word)(one.text_at + at), .dst = window, .bytes = (embed_word)bytes});
        mmgr_line_put_n(args->out, window, bytes);
        at += bytes;
    }
    return 1;
}

// One call of servers_text_get as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersPathOutErrMsgFromToCfg *args;
    int result;
} CliStoresJobServersTextGet;

// the job of servers_text_get, run by the thread that holds the claim of the stores
static void cli_servers_text_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobServersTextGet *const call = (CliStoresJobServersTextGet *)context;
    call->result = cli_servers_text_get_run(call->args);
}

int servers_text_get(const ServersPathOutErrMsgFromToCfg *args)
{
    CliStoresJobServersTextGet call = {args, 0};
    servers_stores_run(cli_servers_text_get_job, &call);
    return call.result;
}

static char *cli_servers_text_alloc_run(const ServersPathSizeTypeCtx *args)
{
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = args->path, .key_out = key);
    const unsigned int place =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_servers_texts, .key = key);
    if (place == KEYED_NONE)
    {
        *args->size_pointer = 0ULL;
        return NULL;
    }
    KeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_servers_texts.page[place / KEYED_PAGE],
                            .offset = (embed_word)(place % KEYED_PAGE) * sizeof(one),
                            .dst = &one,
                            .bytes = sizeof(one)});
    *args->size_pointer = one.text_size;
    char *const reserved = g_platform_guard->temporary_buf_alloc(one.text_size + 1ULL, g_servers_owner);
    if (reserved != NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = one.cell, .offset = (embed_word)one.text_at, .dst = reserved, .bytes = (embed_word)one.text_size});
        reserved[one.text_size] = '\0';
    }
    return reserved;
}

// One call of servers_text_alloc as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersPathSizeTypeCtx *args;
    char *result;
} CliStoresJobServersTextAlloc;

// the job of servers_text_alloc, run by the thread that holds the claim of the stores
static void cli_servers_text_alloc_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobServersTextAlloc *const call = (CliStoresJobServersTextAlloc *)context;
    call->result = cli_servers_text_alloc_run(call->args);
}

char *servers_text_alloc(const ServersPathSizeTypeCtx *args)
{
    CliStoresJobServersTextAlloc call = {args, NULL};
    servers_stores_run(cli_servers_text_alloc_job, &call);
    return call.result;
}

static int cli_servers_text_measure_run(const ServersPathSizeTypeCfg *args)
{
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = args->path, .key_out = key);
    const unsigned int place =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_servers_texts, .key = key);
    *args->size_pointer = 0ULL;
    if (place == KEYED_NONE)
    {
        return 0;
    }
    KeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_servers_texts.page[place / KEYED_PAGE],
                            .offset = (embed_word)(place % KEYED_PAGE) * sizeof(one),
                            .dst = &one,
                            .bytes = sizeof(one)});
    *args->size_pointer = one.text_size;
    return 1;
}

// One call of servers_text_measure as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersPathSizeTypeCfg *args;
    int result;
} CliStoresJobServersTextMeasure;

// the job of servers_text_measure, run by the thread that holds the claim of the stores
static void cli_servers_text_measure_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobServersTextMeasure *const call = (CliStoresJobServersTextMeasure *)context;
    call->result = cli_servers_text_measure_run(call->args);
}

int servers_text_measure(const ServersPathSizeTypeCfg *args)
{
    CliStoresJobServersTextMeasure call = {args, 0};
    servers_stores_run(cli_servers_text_measure_job, &call);
    return call.result;
}

// The parse of a file that the editor has open. It is its server's semantic tokens and folding ranges,
// where its server gives them. It is none where no server reads the file, or where its server gets the file as a slice.
// Then orior's highlighter colors it, and the call does not ask its server.
//
// The store keeps a parse by the file's key with its text's hash, until the file's text changes. The call reads one
// parse at a time. Thus a request for the same parse in the meantime waits for it, and the answer comes from the store.
// The call writes the answer into the storage that its answers fill.

// The head of a parse cached: its text's hash, whether it is orior's own, and its lines', runs', folds' and spans'
// counts
typedef struct
{
    unsigned long long hash;
    unsigned int integer;
    unsigned int lines;
    unsigned int runs;
    unsigned int folds;
    unsigned int ranges;
} CliServersParseHead;
// the max token types a server's legend names
#define CLI_SERVERS_LEGEND 256u

typedef struct
{
    unsigned int count;
    embed_word size;
    const char *what;
    unsigned int runs;
    unsigned int lines;
    unsigned int folds;
    unsigned int ranges;
    const CliServersParseHead *head;
    void *into;
    const char *stored;
    unsigned long long *at;
    const char *key;
    unsigned long long hash;
    char *stored_out;
    const void *from;
    const char *path;
    const char *name;
    unsigned long long size_u64;
    Lsp *server;
    const char *method;
    const char *uri;
    unsigned long long wait;
    LspAnswer *answer;
    VerbaLinea *err_msg;
    const unsigned char *legend;
    unsigned int legends;
    VerbaLinea *out;
} ServersParseCtx;
unsigned long long servers_hash_get(const ServersReadStateCtx *args)
{
    unsigned long long hash = 14695981039346656037ULL;
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        hash = (hash ^ (unsigned char)args->text[at]) * 1099511628211ULL;
    }
    return hash;
}

static void cli_servers_forget_tokens_run(void)
{
    for (unsigned int at = 0u; at < s_servers_parses.entries; at += 1u)
    {
        KeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_servers_parses.page[at / KEYED_PAGE],
                                .offset = (embed_word)(at % KEYED_PAGE) * sizeof(one),
                                .dst = &one,
                                .bytes = sizeof(one)});
        CliServersParseHead head = {0ULL, 1u, 0u, 0u, 0u, 0u};
        if (one.used && (one.text_size >= sizeof(head)))
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = one.cell, .offset = (embed_word)one.text_at, .dst = &head, .bytes = sizeof(head)});
        }
        if (one.used && !head.integer)
        {
            EMBED_CALL(keyed_table.remove_at, KeyedCfg, .keyed_out = &s_servers_parses, .at = at);
        }
    }
}

// One call of servers_forget_tokens as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    int ran;
} CliStoresJobServersForgetTokens;

// the job of servers_forget_tokens, run by the thread that holds the claim of the stores
static void cli_servers_forget_tokens_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobServersForgetTokens *const call = (CliStoresJobServersForgetTokens *)context;
    call->ran = 1;
    cli_servers_forget_tokens_run();
}

void servers_forget_tokens(void)
{
    CliStoresJobServersForgetTokens call = {0};
    servers_stores_run(cli_servers_forget_tokens_job, &call);
}

// A batch of changes made on the disk while the tree's check is on. Each server gets a note of them.
// A server that checks a file at a time gets again each file that the editor has open. It then reads that file against
// a header or a module that changed under it.
//
// A gone file loses its diagnostics, and the checkers read each changed file again. The check then checks the changed
// files again. With them go the files of the tree whose includes or imports name one of them as a word. Each such file
// is of the same toolchain.

// the toolchain of a file no server of the round serves
#define CLI_SERVERS_CHANGED_NONE 0xffffffffu

// The round, a record of the call that makes it, with each part in a cell of its size given back as the round ends. The
// parts are the tree's files one after another, each with a 0 at its end, and a place for each. Also the files to check
// again, and each changed file's toolchain. Last, the toolchains of the round, the language each serves, and how many
// there are and may be. Last, the spec that a look for a toolchain reads into
typedef struct
{
    char *tree_paths;
    const char **tree;
    unsigned int trees;
    const char **again;
    unsigned int agains;
    unsigned int *file_tool;
    char (*tool)[NAME_MAX_LEN];
    char (*tool_language)[NAME_MAX_LEN];
    unsigned int tools;
    unsigned int tools_max;
    ServerSpec spec;
} CliServersChanged;

// What the servers receive of a round: the line that holds it, and whether a change is on it yet. Also the line that
// holds the URIs of the gone files, each with a 0 at its end
typedef struct
{
    VerbaLinea *events;
    int written;
    VerbaLinea *deleted;
} CliServersEvents;

typedef struct
{
    const char *file;
    const char **from;
    unsigned long long *size_pointer;
    const char *line;
    unsigned long long length;
    const char *stem;
    unsigned long long size;
    const char *text;
    unsigned int tool;
    const char *const *files;
    unsigned int count;
    const char *path;
    const char *events;
    const char *uri;
    const ServersSink *sink;
    const char *root;
    CliServersChanged *batch;
} ServersChangedCtx;
// the toolchain whose server serves the language `file` opens as: its place among the round's, or
// CLI_SERVERS_CHANGED_NONE where none does
EMBED_INLINE unsigned int changed_tool_get(const ServersChangedCtx *args)
{
    char id[NAME_MAX_LEN];
    if (!EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = args->file, .id_out = id))
    {
        return CLI_SERVERS_CHANGED_NONE;
    }
    for (unsigned int at = 0u; at < args->batch->tools; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->batch->tool_language[at], .other = id, .cap = POOL_BYTES}))
        {
            return (args->batch->tool[at][0] != '\0') ? at : CLI_SERVERS_CHANGED_NONE;
        }
    }
    if (args->batch->tools == args->batch->tools_max)
    {
        return CLI_SERVERS_CHANGED_NONE;
    }
    const unsigned int at = args->batch->tools;
    memor.cpy(&(MemoriaCfg){.dst = args->batch->tool_language[at],
                            .src = id,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = POOL_BYTES}) + 1u});
    args->batch->tool[at][0] = '\0';
    if (EMBED_CALL(servers_language_internal.spec_for, ServersLanguageCtx, .language = id, .spec = &args->batch->spec))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->batch->tool[at],
            .src = args->batch->spec.tool,
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->batch->spec.tool, .cap = POOL_BYTES}) + 1u});
    }
    args->batch->tools += 1u;
    return (args->batch->tool[at][0] != '\0') ? at : CLI_SERVERS_CHANGED_NONE;
}

// the stem of the file `file`: its name without its last extension, into `from` and `size`: 1, or 0 where it has none
EMBED_INLINE int changed_stem(const ServersChangedCtx *args)
{
    const char **from = args->from;
    unsigned long long *size = args->size_pointer;
    const char *name = args->file;
    const unsigned long long name_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->file,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->file + name_end) : name;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
    if ((length == 0ULL) || (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "..", .cap = POOL_BYTES})))
    {
        return 0;
    }
    unsigned long long dot = length;
    for (unsigned long long at = 1ULL; at < length; at += 1ULL)
    {
        dot = (name[at] == '.') ? at : dot;
    }
    *from = name;
    *size = dot;
    return 1;
}

// whether `size` bytes of `stem` are in the line as a word, with no character, digit or `_` either side
EMBED_INLINE int changed_word(const ServersChangedCtx *args)
{
    unsigned long long length = args->length;
    unsigned long long size = args->size;
    unsigned long long from = 0ULL;
    unsigned long long at = 0ULL;
    while ((size > 0ULL) &&
           EMBED_CALL(text_size_at.find, TextSizeAtCfg, .text = args->line + from, .length_value = length - from,
                      .required = args->stem, .size = size, .at_pointer = &at))
    {
        const unsigned long long start = from + at;
        const unsigned long long end = start + size;
        unsigned long long reserved = 0ULL;
        const unsigned int before = (start > 0ULL)
                                        ? EMBED_CALL(text_text_length.character_before, TextLengthCfg,
                                                     .text = args->line, .end_value = start, .length = &reserved)
                                        : 0u;
        const unsigned int after = (end < length)
                                       ? EMBED_CALL(platform_text_at.character, TextAtCfg, .text = args->line,
                                                    .size = length, .at = end, .length = &reserved)
                                       : 0u;
        const int bounded_before =
            (start == 0ULL) || (!EMBED_CALL(text_table.alphanumeric, TextCfg, .character = before) && (before != '_'));
        const int bounded_after =
            (end == length) || (!EMBED_CALL(text_table.alphanumeric, TextCfg, .character = after) && (after != '_'));
        if (bounded_before && bounded_after)
        {
            return 1;
        }
        from = start + 1ULL;
    }
    return 0;
}

static int servers_line_names(const ServersSizeLengthCtx *args)
{
    static const char *const s_starts[5] = {"#include", "import ", "from ", "use ", "mod "};
    int starts = 0;
    unsigned int one = 0u;
    while (!starts && (one < 5u))
    {
        starts = EMBED_CALL(text_size_prefix.starts, TextSizePrefixCfg, .text = args->line_text, .size = args->length,
                            .prefix = s_starts[one]);
        one += 1u;
    }
    return starts && EMBED_CALL(changed_word, ServersChangedCtx, .line = args->line_text, .length = args->length,
                                .stem = args->stem, .size = args->size);
}

// whether a line of the `size` bytes of `text` names, as a word, one of the stems of the changed files of the toolchain
// `tool`. The line must include, import or use another
EMBED_INLINE int changed_text_names(const ServersChangedCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long at = 0ULL;
    while (at < size)
    {
        unsigned long long end = at;
        end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = end, .size = size,
                         .set = "\n");
        const unsigned long long cut = ((end > at) && (text[end - 1ULL] == '\r')) ? end - 1ULL : end;
        const char *const line =
            text + at + EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = text + at, .size = cut - at);
        const unsigned long long length = (unsigned long long)((text + cut) - line);
        for (unsigned int file = 0u; file < args->count; file += 1u)
        {
            const char *stem = NULL;
            unsigned long long stem_size = 0ULL;
            if ((args->batch->file_tool[file] == args->tool) &&
                EMBED_CALL(changed_stem, ServersChangedCtx, .batch = args->batch, .file = args->files[file],
                           .from = &stem, .size_pointer = &stem_size) &&
                EMBED_CALL(servers_size_length_internal.line_names, ServersSizeLengthCtx, .line_text = line,
                           .length = length, .stem = stem, .size = stem_size))
            {
                return 1;
            }
        }
        at = end + 1ULL;
    }
    return 0;
}

// the same of the file at `path`, read where it lies
EMBED_INLINE int changed_names(const ServersChangedCtx *args)
{
    const char *path = args->path;
    unsigned long long size = 0ULL;
    const unsigned char *const mapped = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                   .size_pointer = &size, .owner = g_servers_owner);
    if (mapped == NULL)
    {
        return 0;
    }
    const int names =
        EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = (const char *)mapped, .size = size) &&
        EMBED_CALL(changed_text_names, ServersChangedCtx, .batch = args->batch, .text = (const char *)mapped,
                   .size = size, .tool = args->tool, .files = args->files, .count = args->count);
    g_platform_guard->buf_release((void *)(embed_word)mapped, g_servers_owner);
    return names;
}

// a key whose file no longer exists, taken out of the stored diagnostics and reported to the servers. The call records
// its URI among the gone
static void changed_removed_find(const EachKeyedEntryCfg *args)
{
    CliServersEvents *const events = args->context;
    // the key and the URI beside it, each a path's length at max, read out of the entry's cell
    char key[PATH_MAX_LEN];
    char uri[PATH_MAX_LEN];
    const unsigned long long key_bytes =
        (args->entry.key_size < sizeof(key)) ? args->entry.key_size : (sizeof(key) - 1u);
    const unsigned long long uri_bytes =
        (args->entry.adjacent_size < sizeof(uri)) ? args->entry.adjacent_size : (sizeof(uri) - 1u);
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->entry.cell, .offset = 0u, .dst = key, .bytes = (embed_word)key_bytes});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                 .offset = (embed_word)args->entry.key_size + 1u,
                                                                 .dst = uri,
                                                                 .bytes = (embed_word)uri_bytes});
    key[key_bytes] = '\0';
    uri[uri_bytes] = '\0';
    char path[PATH_MAX_LEN];
    if (EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = uri, .length = uri_bytes, .path_out = path) &&
        !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path) &&
        !EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = path))
    {
        mmgr_line_put_n(events->deleted, uri, uri_bytes + 1ULL);
        mmgr_line_put(events->events, events->written ? ",{\"uri\":" : "{\"uri\":");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = events->events, .text = uri,
                   .length = uri_bytes);
        mmgr_line_put(events->events, ",\"type\":3}");
        events->written = 1;
        EMBED_CALL(keyed_key_adjacent.remove, KeyedKeyAdjacentCfg, .keyed_out = &s_servers_published, .key = key);
    }
}

// The servers a round goes to: each server referenced, whether it checks a file at a time, and their count
typedef struct
{
    Lsp *server[SERVERS_MAX];
    int coordinates[SERVERS_MAX];
    unsigned int count;
} ChangedServers;

// each running server referenced, as a job of the servers' table
static void changed_servers_job(void *context)
{
    // Explicit cast reads the context as the servers gathered
    ChangedServers *const servers = (ChangedServers *)context;
    for (unsigned int at = 0u; at < SERVERS_MAX; at += 1u)
    {
        if (s_servers.running[at].used)
        {
            servers->server[servers->count] = s_servers.running[at].lsp;
            servers->coordinates[servers->count] = (s_servers.running[at].spec.checks[0] != '\0');
            EMBED_CALL(lsp_context.ref, LspContextCfg, .lsp = servers->server[servers->count]);
            servers->count += 1u;
        }
    }
}

// each server notified of the round, and a server that checks a file at a time given again each file the editor has
// open
EMBED_INLINE void changed_servers_send(const ServersChangedCtx *args)
{
    // the running servers gathered and referenced in a job, and each sent the round after it
    ChangedServers servers = {{NULL}, {0}, 0u};
    servers_table_run(changed_servers_job, &servers);
    const unsigned int count = servers.count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char quiet[256];
        VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
        (void)EMBED_CALL(lsp_err_msg_length.notify, LspErrMsgLengthCfg, .lsp = servers.server[at],
                         .method = "workspace/didChangeWatchedFiles", .params = args->events, .length = args->size,
                         .err_msg = &ignored);
        if (!servers.coordinates[at])
        {
            EMBED_CALL(servers_server_command_internal.reread_open, ServersServerCommandCtx,
                       .server = servers.server[at]);
        }
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = servers.server[at]);
    }
}

// the file of the URI `uri`, gone, reported to have no diagnostics
EMBED_INLINE void changed_removed_emit(const ServersChangedCtx *args)
{
    const char *uri = args->uri;
    char path[PATH_MAX_LEN];
    // changed_removed_find puts a URI among the gone only once the same read of its path took it. Thus the read here
    // never refuses
    if ((args->sink->diagnostics == NULL) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        !EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = uri,
                    .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .path_out = path))
    {
        return;
    }
    char displayed[PATH_MAX_LEN];
    VerbaLinea where = {displayed, sizeof(displayed), 0ULL};
    EMBED_CALL(servers_path_err_msg_internal.tree_path, ServersPathErrMsgCtx, .tree = args->sink->tree, .path = path,
               .out = &where);
    if (mmgr_line_finish(&where) != 0ULL)
    {
        EMBED_CALL(args->sink->diagnostics, ServerDiagnosticsCfg, .context = args->sink->context, .path = displayed,
                   .item = NULL, .count = 0u);
    }
}

// A round's events gathered: the round, the URIs of the files gone and the events' text. Each is in a cell of the
// temporary tier with its line. Last, the events written
typedef struct
{
    const ServersChangedCtx *args;
    char *uris;
    char *changes_json;
    VerbaLinea deleted;
    VerbaLinea line;
    CliServersEvents events;
} ChangedEvents;

// the round's events written, each file changed and each file gone that the published diagnostics name, as a job of
// the stores ring
static void changed_events_job(void *context)
{
    // Explicit cast reads the context as the events gathered
    ChangedEvents *const changed = (ChangedEvents *)context;
    // a change's URI is at max a path's, written with every byte escaped; a URI gone is one stored beside its key
    const unsigned long long stored = EMBED_CALL(keyed_table.listed_size, KeyedCfg, .keyed = &s_servers_published);
    const unsigned long long removed_capacity = stored + 1ULL;
    const unsigned long long capacity =
        (((unsigned long long)changed->args->count + s_servers_published.entries) * 32ULL) +
        ((unsigned long long)changed->args->count * PATH_MAX_LEN * 6ULL) + (stored * 6ULL) + 32ULL;
    changed->uris = g_platform_guard->temporary_buf_alloc(removed_capacity, g_servers_owner);
    changed->changes_json = g_platform_guard->temporary_buf_alloc(capacity, g_servers_owner);
    changed->deleted = mmgr_line_over(changed->uris, removed_capacity);
    changed->line = mmgr_line_over(changed->changes_json, capacity);
    changed->events = (CliServersEvents){&changed->line, 0, &changed->deleted};
    mmgr_line_put(&changed->line, "{\"changes\":[");
    for (unsigned int at = 0u; at < changed->args->count; at += 1u)
    {
        char path[PATH_MAX_LEN];
        char uri[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = changed->args->root,
                   .relative = changed->args->files[at], .joined = path);
        EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = path, .uri_out = uri);
        mmgr_line_put(&changed->line, changed->events.written ? ",{\"uri\":" : "{\"uri\":");
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &changed->line, .text = uri,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}));
        mmgr_line_put(&changed->line, ",\"type\":2}");
        changed->events.written = 1;
    }
    EMBED_CALL(keyed_each_table.each, KeyedEachCfg, .keyed = &s_servers_published, .each = changed_removed_find,
               .context = &changed->events);
    mmgr_line_put(&changed->line, "]}");
}

// the servers notified of the files changed under `root` and of each file gone, and each gone reported to have no
// diagnostics
EMBED_INLINE void changed_emit(const ServersChangedCtx *args)
{
    // the events gathered in a job, and sent to the servers after it
    ChangedEvents changed = {args, NULL, NULL, {NULL, 0ULL, 0ULL}, {NULL, 0ULL, 0ULL}, {NULL, 0, NULL}};
    servers_stores_run(changed_events_job, &changed);
    char *const uris = changed.uris;
    char *const changes_json = changed.changes_json;
    const VerbaLinea line = changed.line;
    const VerbaLinea deleted = changed.deleted;
    const CliServersEvents events = changed.events;
    if (mmgr_line_ok(&line) && events.written)
    {
        EMBED_CALL(changed_servers_send, ServersChangedCtx, .batch = args->batch, .events = line.out, .size = line.at);
    }
    g_platform_guard->buf_release(changes_json, g_servers_owner);
    const unsigned long long removed_size = mmgr_line_ok(&deleted) ? deleted.at : 0ULL;
    for (unsigned long long at = 0ULL; at < removed_size;
         at += cellul.len(&(CatenaFinitaCfg){.src = uris + at, .cap = POOL_BYTES}) + 1ULL)
    {
        EMBED_CALL(changed_removed_emit, ServersChangedCtx, .batch = args->batch, .uri = uris + at, .sink = args->sink);
    }
    g_platform_guard->buf_release(uris, g_servers_owner);
}

// the round's cells given back, and the round cleared
EMBED_INLINE void changed_released(CliServersChanged *batch)
{
    g_platform_guard->buf_release(batch->tree_paths, g_servers_owner);
    g_platform_guard->buf_release(batch->tree, g_servers_owner);
    g_platform_guard->buf_release(batch->again, g_servers_owner);
    g_platform_guard->buf_release(batch->file_tool, g_servers_owner);
    g_platform_guard->buf_release(batch->tool, g_servers_owner);
    g_platform_guard->buf_release(batch->tool_language, g_servers_owner);
    memor.set(&(MemoriaCfg){.dst = batch, .val = 0, .bytes = sizeof(*batch)});
}

// the tree's files under `root` listed and the round's parts taken for `count` files changed: 1, or 0 where the cells
// cannot meet them
EMBED_INLINE int changed_alloc(const ServersChangedCtx *args)
{
    const char *root = args->root;
    unsigned long long size = 0ULL;
    args->batch->tree_paths = EMBED_CALL(servers_root_size_internal.check_tree_files, ServersRootSizeCtx, .root = root,
                                         .size_pointer = &size);
    for (unsigned long long at = 0ULL; (args->batch->tree_paths != NULL) && (at < size); at += 1ULL)
    {
        args->batch->trees += (args->batch->tree_paths[at] == '\0') ? 1u : 0u;
    }
    const unsigned long long positions = (unsigned long long)args->batch->trees + 1ULL;
    args->batch->tree = (args->batch->tree_paths != NULL)
                            ? g_platform_guard->temporary_buf_alloc(positions * sizeof(char *), g_servers_owner)
                            : NULL;
    args->batch->again =
        (args->batch->tree != NULL)
            ? g_platform_guard->temporary_buf_alloc((positions + args->count) * sizeof(char *), g_servers_owner)
            : NULL;
    args->batch->file_tool = (args->batch->again != NULL)
                                 ? g_platform_guard->temporary_buf_alloc(
                                       ((unsigned long long)args->count + 1ULL) * sizeof(unsigned int), g_servers_owner)
                                 : NULL;
    if (args->batch->file_tool == NULL)
    {
        return 0;
    }
    // each changed file goes to one toolchain at most
    args->batch->tools_max = args->count;
    const unsigned long long names = ((unsigned long long)args->batch->tools_max + 1ULL) * NAME_MAX_LEN;
    args->batch->tool = g_platform_guard->temporary_buf_alloc(names, g_servers_owner);
    args->batch->tool_language =
        (args->batch->tool != NULL) ? g_platform_guard->temporary_buf_alloc(names, g_servers_owner) : NULL;
    unsigned long long at = 0ULL;
    for (unsigned int file = 0u; file < args->batch->trees; file += 1u)
    {
        args->batch->tree[file] = args->batch->tree_paths + at;
        at += cellul.len(&(CatenaFinitaCfg){.src = args->batch->tree_paths + at, .cap = POOL_BYTES}) + 1ULL;
    }
    return args->batch->tool_language != NULL;
}

void servers_on_change(const ServersRootSinkCountCfg *args)
{
    // the state of this call
    CliServersChanged batch_record;
    memor.set(&(MemoriaCfg){.dst = &batch_record, .val = 0, .bytes = sizeof(batch_record)});
    CliServersChanged *const batch = &batch_record;
    ServersSink emit;
    if (!EMBED_CALL(servers_files_count_internal.check_files_change, ServersFilesCountCtx, .root = args->root,
                    .files = args->files, .count = args->count, .sink_out = &emit))
    {
        return;
    }
    EMBED_CALL(changed_emit, ServersChangedCtx, .batch = batch, .root = args->root, .files = args->files,
               .count = args->count, .sink = &emit);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        char path[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = args->files[at], .joined = path);
        unsigned long long size = 0ULL;
        const unsigned char *const mapped = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                       .size_pointer = &size, .owner = g_servers_owner);
        const int integer = (mapped != NULL) && EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg,
                                                           .bytes = (const char *)mapped, .size = size);
        g_platform_guard->buf_release((void *)(embed_word)mapped, g_servers_owner);
        if (integer)
        {
            EMBED_CALL(servers_path_size_root_sink_internal.run_checkers, ServersPathSizeRootSinkCtx,
                       .root = args->root, .path = path, .text = NULL, .size = 0ULL, .disk = 1, .sink = &emit);
        }
    }
    if (!EMBED_CALL(changed_alloc, ServersChangedCtx, .batch = batch, .root = args->root, .count = args->count))
    {
        changed_released(batch);
        return;
    }
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        char path[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = args->files[at], .joined = path);
        if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path))
        {
            batch->again[batch->agains] = args->files[at];
            batch->agains += 1u;
        }
    }
    int stems = 0;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const char *stem = NULL;
        unsigned long long size = 0ULL;
        batch->file_tool[at] = EMBED_CALL(changed_tool_get, ServersChangedCtx, .batch = batch, .file = args->files[at]);
        stems |= (batch->file_tool[at] != CLI_SERVERS_CHANGED_NONE) &&
                 EMBED_CALL(changed_stem, ServersChangedCtx, .batch = batch, .file = args->files[at], .from = &stem,
                            .size_pointer = &size);
    }
    for (unsigned int other = 0u; stems && (other < batch->trees); other += 1u)
    {
        int again = 0;
        for (unsigned int at = 0u; !again && (at < batch->agains); at += 1u)
        {
            again = (cellul.eq(
                &(CatenaFinitaCfg){.src = batch->again[at], .other = batch->tree[other], .cap = POOL_BYTES}));
        }
        const unsigned int tool =
            again ? CLI_SERVERS_CHANGED_NONE
                  : EMBED_CALL(changed_tool_get, ServersChangedCtx, .batch = batch, .file = batch->tree[other]);
        char path[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = batch->tree[other],
                   .joined = path);
        if ((tool != CLI_SERVERS_CHANGED_NONE) &&
            EMBED_CALL(changed_names, ServersChangedCtx, .batch = batch, .path = path, .tool = tool,
                       .files = args->files, .count = args->count))
        {
            batch->again[batch->agains] = batch->tree[other];
            batch->agains += 1u;
        }
    }
    (void)EMBED_CALL(servers_files_internal.check_files, ServersServersFilesCtx, .root = args->root,
                     .files = batch->again, .count = batch->agains, .sink = &emit);
    changed_released(batch);
}

// A server that gets the tree's slices verifies the text, and does nothing else. It gets slices and
// publishes their problems, and no request reaches it. It runs only while something asks it. Each slice that it gets is
// an ask. A file that the tree's check slices waits on it until the check lets the file go.
//
// A watcher lets it go once nothing waits on it, no slice owes its diagnostics, and the tree's check does not run. It
// must also be quiet for as long as its asks of the last minute earn it. That is SERVERS_QUIET_MIN, and
// SERVERS_QUIET_EACH more for each ask, SERVERS_QUIET_MAX at max. The watcher ends it with no file closed. Thus
// what it published stays.
//
// The next slice of a file that it got starts it again. The file opens with its stored slice and the editor's text. The
// store keeps the language that each sliced file opened as by its key.

// how often the watcher looks, in milliseconds, and the max sliced files whose language the store keeps
#define CLI_SERVERS_SAVE_LOOK 500ULL
#define CLI_SERVERS_SAVE_FILES 256u

// the languages that the sliced files opened as, by their keys
static Keyed s_languages = {"sliced languages", {NULL}, 0u, CLI_SERVERS_SAVE_FILES};
// the jobs that read and write the languages of the sliced files, one at a time, on a claim and job ring of their own
static JobRing s_languages_jobs = JOB_RING_INIT(s_languages_jobs);

// `run` with `context` run as one job of the languages ring
static void languages_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_languages_jobs, run, context);
}
// the watcher, and whether it started, which jobs of the servers' table alone read and write
static Thread s_watcher;
static int s_watching;

typedef struct
{
    const Lsp *server;
    const ServerRunning *one;
    unsigned long long now;
    int waits;
    const char *path;
    char *language;
} ServersSaveCtx;
// the running place of `server` given the tree's slices, SERVERS_MAX where none is. The call runs in a job of the
// servers' table
EMBED_INLINE unsigned int save_position(const ServersSaveCtx *args)
{
    for (unsigned int at = 0u; at < SERVERS_MAX; at += 1u)
    {
        const ServerRunning *const one = &s_servers.running[at];
        if (one->used && (one->lsp == args->server) && one->spec.slices)
        {
            return at;
        }
    }
    return SERVERS_MAX;
}

// how many asks of the running place `one` came within the last minute, `now` the time
EMBED_INLINE unsigned int save_requests_recent(const ServersSaveCtx *args)
{
    const unsigned int saved =
        (args->one->pending_requests < SERVERS_REQUESTS) ? (unsigned int)args->one->pending_requests : SERVERS_REQUESTS;
    unsigned int recent = 0u;
    for (unsigned int at = 0u; at < saved; at += 1u)
    {
        recent += ((args->now - args->one->requested[at]) <= SERVERS_REQUESTS_WITHIN) ? 1u : 0u;
    }
    return recent;
}

// the quiet after which the watcher lets the running place `one` go, `now` the time
EMBED_INLINE unsigned long long save_quiet(const ServersSaveCtx *args)
{
    const unsigned long long earned =
        SERVERS_QUIET_MIN + ((unsigned long long)save_requests_recent(args) * SERVERS_QUIET_EACH);
    return (earned < SERVERS_QUIET_MAX) ? earned : SERVERS_QUIET_MAX;
}

// The servers that the watcher lets go: each server, and their count
typedef struct
{
    Lsp *going[SERVERS_MAX];
    unsigned int goes;
} SaveGoing;

// each server of the slices that nothing waits on and that was quiet long enough taken out of its place. The call
// runs as a job of the servers' table
static void save_going_job(void *context)
{
    // Explicit cast reads the context as the servers that go
    SaveGoing *const going = (SaveGoing *)context;
    const unsigned long long now = clock_milliseconds();
    for (unsigned int at = 0u; at < SERVERS_MAX; at += 1u)
    {
        ServerRunning *const one = &s_servers.running[at];
        if (one->used && one->spec.slices && (one->waits == 0u) &&
            ((now - one->quiet_from) >= EMBED_CALL(save_quiet, ServersSaveCtx, .one = one, .now = now)))
        {
            one->used = 0;
            going->going[going->goes] = one->lsp;
            going->goes += 1u;
        }
    }
}

// The watcher: every CLI_SERVERS_SAVE_LOOK, it looks at the servers that get the tree's slices. It lets each go once
// nothing waits on it and it was quiet for long enough. No caller waits for the watcher, and a look works in cells of
// the pool. Thus each look holds a pass of the pool, and the watcher holds none while it pauses. Where the pool refuses
// the pass, the process ends, and the watcher ends with it
static void save_watch(void *context)
{
    (void)context;
    PlatformPoolPass pass;
    for (;;)
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx,
                   .milliseconds = (unsigned int)CLI_SERVERS_SAVE_LOOK);
        if (!platform_pool_pass_entered(&pass))
        {
            return;
        }
        // a slice that owes its diagnostics, or a check of the tree that runs, keeps every one
        if (!servers_slices_pending() && !servers_checking())
        {
            // the quiet servers taken out of their places in a job, and each stopped after it
            SaveGoing going = {{NULL}, 0u};
            servers_table_run(save_going_job, &going);
            for (unsigned int at = 0u; at < going.goes; at += 1u)
            {
                EMBED_CALL(servers_path_lsp_internal.stop_later, ServersPathLspCtx, .lsp = going.going[at]);
            }
        }
        platform_pool_pass_left(&pass);
    }
}

// the watcher started, once. The call runs in a job of the servers' table, which no two threads hold at once
static void save_watcher_start(void)
{
    if (!s_watching)
    {
        s_watcher = (Thread){save_watch, NULL};
        s_watching = EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_watcher);
    }
}

// an ask of `server` counted: its time put in its ring and its quiet begun again, and the waits on it moved by `waits`
EMBED_INLINE void save_request_run(const ServersSaveCtx *args)
{
    int waits = args->waits;
    const unsigned int at = save_position(args);
    if (at < SERVERS_MAX)
    {
        ServerRunning *const one = &s_servers.running[at];
        const unsigned long long now = clock_milliseconds();
        if (waits >= 0)
        {
            one->requested[one->pending_requests % SERVERS_REQUESTS] = now;
            one->pending_requests += 1ULL;
        }
        if (waits > 0)
        {
            one->waits = one->waits + 1u;
        }
        else if ((waits < 0) && (one->waits > 0u))
        {
            one->waits = one->waits - 1u;
        }
        else
        {
            one->waits = one->waits;
        }
        one->quiet_from = now;
    }
    if (at < SERVERS_MAX)
    {
        save_watcher_start();
    }
}

// One call of save_request as a job of the servers_table: its arguments, and its result as the job ends
typedef struct
{
    const ServersSaveCtx *args;
} CliServersTableJobSaveRequest;

// the job of save_request, run by the thread that holds the claim of the servers_table
static void save_request_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliServersTableJobSaveRequest *const call = (const CliServersTableJobSaveRequest *)context;
    save_request_run(call->args);
}

EMBED_INLINE void save_request(const ServersSaveCtx *args)
{
    CliServersTableJobSaveRequest call = {args};
    servers_table_run(save_request_job, &call);
}

void servers_request_begin(const ServersCtx *args)
{
    EMBED_CALL(save_request, ServersSaveCtx, .server = args->server_read, .waits = 1);
}

void servers_request_end(const ServersCtx *args)
{
    EMBED_CALL(save_request, ServersSaveCtx, .server = args->server_read, .waits = -1);
}

void servers_request_note(const ServersCtx *args)
{
    EMBED_CALL(save_request, ServersSaveCtx, .server = args->server_read, .waits = 0);
}

static void cli_servers_language_note_run(const ServersPathLanguageCtx *args)
{
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = args->path, .key_out = key);
    (void)EMBED_CALL(keyed_key_adjacent.put, KeyedKeyAdjacentCfg, .keyed_out = &s_languages, .key = key,
                     .adjacent_value = args->language, .text = "", .size_value = 0ULL);
}

// One call of servers_language_note as a job of the languages: its arguments, and its result as the job ends
typedef struct
{
    const ServersPathLanguageCtx *args;
} CliLanguagesJobServersLanguageNote;

// the job of servers_language_note, run by the thread that holds the claim of the languages
static void cli_servers_language_note_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliLanguagesJobServersLanguageNote *const call = (const CliLanguagesJobServersLanguageNote *)context;
    cli_servers_language_note_run(call->args);
}

void servers_language_note(const ServersPathLanguageCtx *args)
{
    CliLanguagesJobServersLanguageNote call = {args};
    languages_run(cli_servers_language_note_job, &call);
}

static void cli_servers_language_forgotten_run(const ServersPathLspCtx *args)
{
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = args->path, .key_out = key);
    EMBED_CALL(keyed_key_adjacent.remove, KeyedKeyAdjacentCfg, .keyed_out = &s_languages, .key = key);
}

// One call of servers_language_forgotten as a job of the languages: its arguments, and its result as the job ends
typedef struct
{
    const ServersPathLspCtx *args;
} CliLanguagesJobServersLanguageForgotten;

// the job of servers_language_forgotten, run by the thread that holds the claim of the languages
static void cli_servers_language_forgotten_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliLanguagesJobServersLanguageForgotten *const call =
        (const CliLanguagesJobServersLanguageForgotten *)context;
    cli_servers_language_forgotten_run(call->args);
}

void servers_language_forgotten(const ServersPathLspCtx *args)
{
    CliLanguagesJobServersLanguageForgotten call = {args};
    languages_run(cli_servers_language_forgotten_job, &call);
}

// the language that the sliced file at `path` opened as, into `language`, sized for NAME_MAX_LEN. 1, or 0 where the
// store has none
EMBED_INLINE int save_language_get_run(const ServersSaveCtx *args)
{
    const char *path = args->path;
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = path, .key_out = key);
    const unsigned int place =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_languages, .key = key);
    const int found = place != KEYED_NONE;
    // the language's name is beside the key, a name's length at max
    char named[NAME_MAX_LEN] = "";
    if (found)
    {
        KeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_languages.page[place / KEYED_PAGE],
                                .offset = (embed_word)(place % KEYED_PAGE) * sizeof(one),
                                .dst = &one,
                                .bytes = sizeof(one)});
        const unsigned long long bytes =
            (one.adjacent_size < sizeof(named)) ? one.adjacent_size : (sizeof(named) - 1ULL);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = one.cell, .offset = one.key_size + 1u, .dst = named, .bytes = (embed_word)bytes});
        named[bytes] = '\0';
    }
    VerbaLinea line = {args->language, NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&line, named);
    const int integer = mmgr_line_finish(&line) != 0ULL;
    return found && integer;
}

// One call of save_language_get as a job of the languages: its arguments, and its result as the job ends
typedef struct
{
    const ServersSaveCtx *args;
    int result;
} CliLanguagesJobSaveLanguageGet;

// the job of save_language_get, run by the thread that holds the claim of the languages
static void save_language_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliLanguagesJobSaveLanguageGet *const call = (CliLanguagesJobSaveLanguageGet *)context;
    call->result = save_language_get_run(call->args);
}

EMBED_INLINE int save_language_get(const ServersSaveCtx *args)
{
    CliLanguagesJobSaveLanguageGet call = {args, 0};
    languages_run(save_language_get_job, &call);
    return call.result;
}

Lsp *servers_owner_start(const ServersPathLspCtx *args)
{
    const char *path = args->path;
    Lsp *const running = EMBED_CALL(servers_path_lsp_internal.owner_get, ServersPathLspCtx, .path = path);
    if ((running != NULL) || !EMBED_CALL(servers_path_lsp_internal.slice, ServersPathLspCtx, .path = path))
    {
        return running;
    }
    char language[NAME_MAX_LEN];
    if (!EMBED_CALL(save_language_get, ServersSaveCtx, .path = path, .language = language))
    {
        return NULL;
    }
    // two asks of the file at once start it and open it once
    Lsp *server = EMBED_CALL(servers_path_lsp_internal.owner_get, ServersPathLspCtx, .path = path);
    if (server == NULL)
    {
        ServersTree tree;
        servers_tree_read(&tree);
        const char *const root = tree.root;
        const int has_sink = tree.has_sink;
        const ServersSink sink = tree.sink;
        ServerSpec *const spec =
            has_sink ? g_platform_guard->temporary_buf_alloc(sizeof(ServerSpec), g_servers_owner) : NULL;
        char why[1024];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        server = (spec != NULL) ? EMBED_CALL(servers_language_internal.server, ServersLanguageCtx, .root = root,
                                             .language = language, .sink = &sink, .spec = spec, .err_msg = &err_msg)
                                : NULL;
        unsigned long long size = 0ULL;
        char *const text = (server != NULL) ? EMBED_CALL(servers_path_size_type_internal.text_alloc,
                                                         ServersPathSizeTypeCtx, .path = path, .size_pointer = &size)
                                            : NULL;
        char id[NAME_MAX_LEN];
        if (text != NULL)
        {
            EMBED_CALL(servers_path_language_internal.id_get, ServersPathLanguageCtx, .spec_read = spec, .path = path,
                       .language = language, .id_out = id);
        }
        // a server that could not get the file gives no answer about it
        if ((server != NULL) &&
            ((text == NULL) ||
             !EMBED_CALL(servers_path_size_root_internal.slice_send, ServersPathSizeRootCtx, .server = server,
                         .root = root, .path = path, .id = id, .text = text, .size = size, .err_msg = &err_msg)))
        {
            EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
            server = NULL;
        }
        g_platform_guard->buf_release(text, g_servers_owner);
        g_platform_guard->buf_release(spec, g_servers_owner);
    }
    return server;
}

Lsp *servers_owner_answering(const ServersPathLspCtx *args)
{
    if (servers_path_lsp_internal.slice(args))
    {
        return NULL;
    }
    Lsp *const server = servers_path_lsp_internal.owner_get(args);
    if ((server != NULL) && EMBED_CALL(servers_internal.slicing, ServersCtx, .server_read = server))
    {
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = server);
        return NULL;
    }
    return server;
}

// Each file's diagnostics as its server last gave them, and the checkers' findings. Also what a build
// tool gives a file, and what each Python class's family sets. Also a file's diagnostics passed on whole. First come
// its server's, less its reports of an attribute that a class's family sets and of a name that a build tool gives it.
// Then come each checker's, the checkers in the order of their ids

#define CLI_SERVERS_EMIT_WIDER 64ULL

// The jobs of the stores, one at a time, on a claim and job ring of their own
static JobRing s_stores_jobs = JOB_RING_INIT(s_stores_jobs);

static void servers_stores_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_stores_jobs, run, context);
}

// One put to a store: its record, and whether it went in
typedef struct
{
    const KeyedKeyAdjacentCfg *put;
    int put_in;
} StoresPut;

// the put made, as a job of the stores ring
static void stores_put_job(void *context)
{
    // Explicit cast reads the context as the put
    StoresPut *const put = (StoresPut *)context;
    put->put_in = keyed_append(put->put);
}

static int servers_store_put(const KeyedKeyAdjacentCfg *args)
{
    StoresPut put = {args, 0};
    servers_stores_run(stores_put_job, &put);
    return put.put_in;
}

// the remove made, as a job of the stores ring
static void stores_removed_job(void *context)
{
    // Explicit cast reads the context as the remove's record
    keyed_remove((const KeyedKeyAdjacentCfg *)context);
}

static void servers_store_removed(const KeyedKeyAdjacentCfg *args)
{
    // the job reads a copy of the call's own, which outlives it: the run returns as the job ends
    KeyedKeyAdjacentCfg removed = *args;
    servers_stores_run(stores_removed_job, &removed);
}

// the clear made, as a job of the stores ring
static void stores_cleared_job(void *context)
{
    // Explicit cast reads the context as the clear's record
    keyed_clear((const KeyedNameCfg *)context);
}

static void servers_store_cleared(const KeyedNameCfg *args)
{
    // the job reads a copy of the call's own, which outlives it: the run returns as the job ends
    KeyedNameCfg cleared = *args;
    servers_stores_run(stores_cleared_job, &cleared);
}

// the stores that the code reads a file's report from, in the order of its diagnostics: its server's and its checkers'
#define SERVERS_EMIT_STORES 2u

void servers_uri_get(const ServersPathUriCtx *args)
{
    const char *path = args->path;
    char *uri = args->uri_out;
    EMBED_CALL(lsp_capacity_path.uri_get, LspCapacityPathCfg, .path = path, .uri_out = uri, .capacity = PATH_MAX_LEN);
}

void servers_key_get(const ServersPathKeyCtx *args)
{
    char *key = args->key_out;
    char uri[PATH_MAX_LEN];
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = args->path, .uri_out = uri);
    EMBED_CALL(lsp_length.key_get, LspLengthCfg, .uri = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .key = key);
}

void servers_tree_path(const ServersPathErrMsgCtx *args)
{
    char full_path[PATH_MAX_LEN];
    char full_tree[PATH_MAX_LEN];
    if ((args->tree == NULL) || (args->tree[0] == '\0'))
    {
        mmgr_line_put(args->out, args->path);
        return;
    }
    const char *const integer = EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                           .path = args->path, .full = full_path, .capacity = sizeof(full_path))
                                    ? full_path
                                    : args->path;
    const char *const top = EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = args->tree,
                                       .full = full_tree, .capacity = sizeof(full_tree))
                                ? full_tree
                                : args->tree;
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = top, .cap = POOL_BYTES});
    const int under =
        EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = integer, .other_pointer = top, .size = length) &&
        ((integer[length] == '\0') || (integer[length] == '/') || (integer[length] == '\\'));
    // a file of a folder mounted beside the tree goes by its mount's name
    const Mounts mounts = capacity_names_internal.mounts();
    int mounted = 0;
    for (unsigned int at = 0u; !under && !mounted && (at < mounts.count); at += 1u)
    {
        // each mount read out of the process's cell
        Mount mount;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = mounts.cell, .offset = (embed_word)at * sizeof(Mount), .dst = &mount, .bytes = sizeof(mount)});
        const embed_word base = cellul.len(&(CatenaFinitaCfg){.src = mount.path, .cap = PATH_MAX_LEN});
        mounted =
            EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = integer, .other_pointer = mount.path, .size = base) &&
            ((integer[base] == '\0') || (integer[base] == '/') || (integer[base] == '\\'));
    }
    if (!under && !mounted)
    {
        mmgr_line_put(args->out, integer);
        return;
    }
    char relative[PATH_MAX_LEN];
    EMBED_CALL(path_root_internal.relative, PathRootCtx, .root = top, .path = integer, .relative_out = relative);
    mmgr_line_put(args->out, relative);
}

typedef struct
{
    const Json *json;
    unsigned int item;
    unsigned long long *size_pointer;
    KeyedEntry entry;
    KeyedEntry *entry_out;
    unsigned long long at;
    unsigned long long size;
    const char *required;
    unsigned long long length;
    const char *also;
    unsigned long long also_length;
    const char *key;
    const char *uri;
    const Keyed *keyed;
    unsigned int hash;
    Keyed *keyed_out;
    unsigned int array;
    int filtered;
    int *written;
    VerbaLinea *out;
    ServerDiagnostic *items;
    unsigned int capacity;
    unsigned int *positioned;
} ServersEmitCtx;
// the message of a server's report, NULL where it has none
EMBED_INLINE const char *emit_message_get(const ServersEmitCtx *args)
{
    const Json *json = args->json;
    const unsigned int message = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = args->item, .name = "message");
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = message, .length_pointer = args->size_pointer);
    return (text != NULL) ? text
                          : EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                          .json_read = json, .object = message, .name = "value"),
                                       .length_pointer = args->size_pointer);
}

// the bytes of a text stored as an entry that the code reads at a time, as it looks through the text's lines
#define SERVERS_EMIT_WINDOW 256u

// the end of the line from `at` of the text stored as `entry`: where its break is, or the text's end
EMBED_INLINE unsigned long long emit_line_end(const ServersEmitCtx *args)
{
    unsigned long long at = args->at;
    while (at < args->entry.text_size)
    {
        char window[SERVERS_EMIT_WINDOW];
        const unsigned long long left = args->entry.text_size - at;
        const unsigned long long bytes = (left < sizeof(window)) ? left : sizeof(window);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                     .offset = (embed_word)(args->entry.text_at + at),
                                                                     .dst = window,
                                                                     .bytes = (embed_word)bytes});
        const char *const found =
            memor.chr(&(MemoriaCfg){.src = window, .bytes = (embed_word)bytes, .val = (unsigned char)'\n'});
        if (found != NULL)
        {
            return at + (unsigned long long)(found - window);
        }
        at += bytes;
    }
    return args->entry.text_size;
}

// whether the text stored as `entry`, names one to a line, contains a certain line. That line is `length` bytes of
// `required`, then `also` where the caller gives it, read in its cell
EMBED_INLINE int emit_has_line(const ServersEmitCtx *args)
{
    unsigned long long at = 0ULL;
    while (at < args->entry.text_size)
    {
        const unsigned long long end = EMBED_CALL(emit_line_end, ServersEmitCtx, .entry = args->entry, .at = at);
        const unsigned long long start = args->entry.text_at + at;
        if ((end - at == args->length + args->also_length) &&
            (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                       .offset = (embed_word)start,
                                                                       .src = args->required,
                                                                       .bytes = (embed_word)args->length}) == 0) &&
            ((args->also_length == 0ULL) ||
             (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                        .offset = (embed_word)(start + args->length),
                                                                        .src = args->also,
                                                                        .bytes = (embed_word)args->also_length}) == 0)))
        {
            return 1;
        }
        at = end + 1ULL;
    }
    return 0;
}

static int servers_attribute_get(const ServersLengthCtx *args)
{
    const char **name = args->name_pointer;
    unsigned long long *name_size = args->name_size;
    const char **class_name = args->class_name;
    unsigned long long *class_size = args->class_size;
    static const char s_head[] = "Cannot access attribute \"";
    static const char s_middle[] = "\" for class \"";
    if ((args->message == NULL) || !EMBED_CALL(text_size_prefix.starts, TextSizePrefixCfg, .text = args->message,
                                               .size = args->length, .prefix = s_head))
    {
        return 0;
    }
    *name = args->message + sizeof(s_head) - 1u;
    const unsigned long long rest = args->length - (sizeof(s_head) - 1u);
    *name_size = 0ULL;
    *name_size = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = (*name), .at = *name_size,
                            .size = rest, .set = "\"");
    if ((*name_size == rest) || !EMBED_CALL(text_size_prefix.starts, TextSizePrefixCfg, .text = *name + *name_size,
                                            .size = rest - *name_size, .prefix = s_middle))
    {
        return 0;
    }
    *class_name = *name + *name_size + sizeof(s_middle) - 1u;
    const unsigned long long class_remainder = rest - *name_size - (sizeof(s_middle) - 1u);
    *class_size = 0ULL;
    *class_size = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = (*class_name),
                             .at = *class_size, .size = class_remainder, .set = "\"");
    if (*class_size == class_remainder)
    {
        return 0;
    }
    {
        const unsigned long long lead = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
                                                   .text = *class_name, .at = 0ULL, .size = *class_size, .set = "*");
        *class_name += lead;
        *class_size -= lead;
    }
    *class_size = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = (*class_name),
                             .at = *class_size, .set = "*");
    return 1;
}

// whether a server's report that a class has no such attribute names an attribute that the class's family sets. The
// code keeps what the file's family sets one to a line, as `class attribute`
EMBED_INLINE int emit_supplied_run(const ServersEmitCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const message =
        EMBED_CALL(emit_message_get, ServersEmitCtx, .json = args->json, .item = args->item, .size_pointer = &length);
    const char *name = NULL;
    unsigned long long name_size = 0ULL;
    const char *class_name = NULL;
    unsigned long long class_size = 0ULL;
    if (!EMBED_CALL(servers_length_internal.attribute_get, ServersLengthCtx, .message = message, .length = length,
                    .name_pointer = &name, .name_size = &name_size, .class_name = &class_name,
                    .class_size = &class_size))
    {
        return 0;
    }
    static char s_attribute[1024];
    if (name_size + 1ULL >= sizeof(s_attribute))
    {
        return 0;
    }
    s_attribute[0] = ' ';
    memor.cpy(&(MemoriaCfg){.dst = s_attribute + 1u, .src = name, .bytes = (embed_word)name_size});
    return EMBED_CALL(emit_has_line, ServersEmitCtx, .entry = args->entry, .required = class_name, .length = class_size,
                      .also = s_attribute, .also_length = name_size + 1ULL);
}

// One call of emit_supplied as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersEmitCtx *args;
    int result;
} CliStoresJobEmitSupplied;

// the job of emit_supplied, run by the thread that holds the claim of the stores
static void emit_supplied_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobEmitSupplied *const call = (CliStoresJobEmitSupplied *)context;
    call->result = emit_supplied_run(call->args);
}

EMBED_INLINE int emit_supplied(const ServersEmitCtx *args)
{
    CliStoresJobEmitSupplied call = {args, 0};
    servers_stores_run(emit_supplied_job, &call);
    return call.result;
}

// whether a server's report that a name has no definition names one of `names`, as pyright writes it:
// `"name" is not defined`
EMBED_INLINE int emit_free(const ServersEmitCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const message =
        EMBED_CALL(emit_message_get, ServersEmitCtx, .json = args->json, .item = args->item, .size_pointer = &length);
    static const char s_tail[] = "\" is not defined";
    if ((message == NULL) || (length < sizeof(s_tail)) || (message[0] != '"') ||
        !EMBED_CALL(text_size_suffix.ends, TextSizeSuffixCfg, .text = message, .size = length, .suffix = s_tail))
    {
        return 0;
    }
    return EMBED_CALL(emit_has_line, ServersEmitCtx, .entry = args->entry, .required = message + 1u,
                      .length = length - sizeof(s_tail), .also = "", .also_length = 0ULL);
}

// a name a build tool gives a file counted with the break after it
static void emit_name_measured(const EachNameSizeCfg *args)
{
    unsigned long long *const bytes = args->context;
    *bytes += args->size + 1ULL;
}

// a name a build tool gives a file put on its own line
static void emit_name_append(const EachNameSizeCfg *args)
{
    VerbaLinea *const names = args->context;
    mmgr_line_put_n(names, args->name, args->size);
    mmgr_line_ch(names, '\n');
}

// the names that a build tool gives the file of `key` and `uri`, one to a line. The call gives 1 with their entry into
// `entry_out`, or 0 for a file of no build tool that gives names. The code records them as it checks the text. For a
// file that the editor does not have open, it records them as it reads the text from the disk
EMBED_INLINE int emit_input_names_run(const ServersEmitCtx *args)
{
    const char *key = args->key;
    const char *uri = args->uri;
    KeyedEntry *const entry = args->entry_out;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES});
    static const char s_construct[] = "/sconstruct";
    static const char s_script[] = "/sconscript";
    int construct = (length >= sizeof(s_construct) - 1u);
    int script = (length >= sizeof(s_script) - 1u);
    {
        unsigned int at = 0u;
        while (construct && (at < sizeof(s_construct) - 1u))
        {
            const char one = uri[length - (sizeof(s_construct) - 1u) + at];
            // Explicit cast reads the byte as its code point
            const char lower = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)one});
            construct = (lower == s_construct[at]);
            at += 1u;
        }
    }
    {
        unsigned int at = 0u;
        while (script && (at < sizeof(s_script) - 1u))
        {
            const char one = uri[length - (sizeof(s_script) - 1u) + at];
            // Explicit cast reads the byte as its code point
            const char lower = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)one});
            script = (lower == s_script[at]);
            at += 1u;
        }
    }
    if (!construct && !script)
    {
        return 0;
    }
    const unsigned int stored =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_servers_input, .key = key);
    if (stored != KEYED_NONE)
    {
        *entry = (KeyedEntry){0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_servers_input.page[stored / KEYED_PAGE],
                                .offset = (embed_word)(stored % KEYED_PAGE) * sizeof(*entry),
                                .dst = entry,
                                .bytes = sizeof(*entry)});
        return 1;
    }
    char path[PATH_MAX_LEN];
    // servers_emit_file read the same URI as a path before it called here, and so the read does not fail
    if (!EMBED_CALL(lsp_length_uri.path_get, // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
                    LspLengthUriCfg, .uri = uri, .length = length, .path_out = path))
    {
        return 0; // GCOVR_EXCL_LINE
    }
    unsigned long long build_size = 0ULL;
    const unsigned char *const build = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &build_size, .owner = g_servers_owner);
    if (build == NULL)
    {
        return 0;
    }
    // Each name and a break after it, measured first. A build tool gives names that its file does not hold, as
    // SCons gives its globals, and so the text's size does not bound them
    unsigned long long capacity = 1ULL;
    EMBED_CALL(cli_builds_path_text.build_input_names, CliBuildsPathTextCfg, .path = path, .text = (const char *)build,
               .size = build_size, .each = emit_name_measured, .context = &capacity);
    char *const joined = g_platform_guard->temporary_buf_alloc(capacity, g_servers_owner);
    VerbaLinea supplied = mmgr_line_over(joined, capacity);
    EMBED_CALL(cli_builds_path_text.build_input_names, CliBuildsPathTextCfg, .path = path, .text = (const char *)build,
               .size = build_size, .each = emit_name_append, .context = &supplied);
    g_platform_guard->buf_release((void *)(embed_word)build, g_servers_owner);
    const int integer = mmgr_line_ok(&supplied);
    const int put = EMBED_CALL(keyed_key_adjacent.put, KeyedKeyAdjacentCfg, .keyed_out = &s_servers_input, .key = key,
                               .adjacent_value = "", .text = integer ? supplied.out : "",
                               .size_value = integer ? supplied.at : 0ULL);
    g_platform_guard->buf_release(joined, g_servers_owner);
    const unsigned int placed =
        put ? EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_servers_input, .key = key)
            : KEYED_NONE;
    if (placed != KEYED_NONE)
    {
        *entry = (KeyedEntry){0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_servers_input.page[placed / KEYED_PAGE],
                                .offset = (embed_word)(placed % KEYED_PAGE) * sizeof(*entry),
                                .dst = entry,
                                .bytes = sizeof(*entry)});
    }
    return placed != KEYED_NONE;
}

// One call of emit_input_names as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersEmitCtx *args;
    int result;
} CliStoresJobEmitInputNames;

// the job of emit_input_names, run by the thread that holds the claim of the stores
static void emit_input_names_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobEmitInputNames *const call = (CliStoresJobEmitInputNames *)context;
    call->result = emit_input_names_run(call->args);
}

EMBED_INLINE int emit_input_names(const ServersEmitCtx *args)
{
    CliStoresJobEmitInputNames call = {args, 0};
    servers_stores_run(emit_input_names_job, &call);
    return call.result;
}

// the diagnostics in the array `array` of `json`: its count, 0 where it is no array
EMBED_INLINE unsigned int emit_array_count(const ServersEmitCtx *args)
{
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = args->array,
                      .type = CFG_JSON_ARRAY)
               ? args->json->node[args->array].count
               : 0u;
}

// each report of an array written as orior's diagnostic, after those written, those the filter refuses left out where
// `filtered`
EMBED_INLINE void emit_items_position_run(const ServersEmitCtx *args)
{
    const char *key = args->key;
    const Json *const json = args->json;
    // where the filter asks, the entries of the names supplied for the file and of those its build tool gives, read in
    // their cells
    KeyedEntry supplied = {0, 0u, NULL, 0ULL, 0u, 0u, 0ULL, 0ULL};
    KeyedEntry names = {0, 0u, NULL, 0ULL, 0u, 0u, 0ULL, 0ULL};
    if (args->filtered)
    {
        const unsigned int place =
            EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_servers_supplied, .key = key);
        if (place != KEYED_NONE)
        {
            supplied = (KeyedEntry){0};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_servers_supplied.page[place / KEYED_PAGE],
                                    .offset = (embed_word)(place % KEYED_PAGE) * sizeof(supplied),
                                    .dst = &supplied,
                                    .bytes = sizeof(supplied)});
        }
        (void)EMBED_CALL(emit_input_names, ServersEmitCtx, .key = key, .uri = args->uri, .entry_out = &names);
    }
    for (unsigned int item = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                        .node = args->array, .type = CFG_JSON_ARRAY)
                                 ? json->node[args->array].first
                                 : JSON_NONE;
         item != JSON_NONE; item = json->node[item].next)
    {
        if (args->filtered)
        {
            int dropped = supplied.used &&
                          EMBED_CALL(emit_supplied, ServersEmitCtx, .json = json, .item = item, .entry = supplied);
            dropped = dropped ||
                      (names.used && EMBED_CALL(emit_free, ServersEmitCtx, .json = json, .item = item, .entry = names));
            if (dropped)
            {
                continue;
            }
        }
        // the capacity is the count of every report that the arrays hold, and so each report has a place
        if (*args->positioned < args->capacity) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
        {
            EMBED_CALL(servers_json_internal.diagnostic_get, ServersJsonCtx, .json = json, .one = item,
                       .diagnostic = args->items + *args->positioned);
            *args->positioned += 1u;
        }
    }
}

// One call of emit_items_position as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersEmitCtx *args;
} CliStoresJobEmitItemsPosition;

// the job of emit_items_position, run by the thread that holds the claim of the stores
static void emit_items_position_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliStoresJobEmitItemsPosition *const call = (const CliStoresJobEmitItemsPosition *)context;
    emit_items_position_run(call->args);
}

EMBED_INLINE void emit_items_position(const ServersEmitCtx *args)
{
    CliStoresJobEmitItemsPosition call = {args};
    servers_stores_run(emit_items_position_job, &call);
}

// A file's stored texts copied out: its key and the key's hash. Then each store's text in a cell of the temporary
// tier, with its size and its tokens. Last, the nodes, the most tokens and the bytes of the tree that reads them
typedef struct
{
    const char *key;
    unsigned int hash;
    char *stored[SERVERS_EMIT_STORES];
    unsigned long long sizes[SERVERS_EMIT_STORES];
    unsigned int tokens[SERVERS_EMIT_STORES];
    unsigned int nodes;
    unsigned int tokens_max;
    unsigned long long bytes;
} EmitStored;

// One copy of a file's published diagnostics. It holds the file's key and the hash that finds it. It also holds the
// owner of the copy, and the copy with its size
typedef struct
{
    const char *key;
    unsigned int hash;
    const CellOwner *owner;
    char *copy;
    unsigned long long size;
} EmitPublished;

// the file's published diagnostics copied out, as a job of the stores ring
static void emit_published_job(void *context)
{
    // Explicit cast reads the context as the copy
    EmitPublished *const published = (EmitPublished *)context;
    const unsigned int place = EMBED_CALL(keyed_key.find_hash, KeyedKeyCfg, .keyed = &s_servers_published,
                                          .key = published->key, .hash = published->hash);
    KeyedEntry one = {0};
    if (place != KEYED_NONE)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_servers_published.page[place / KEYED_PAGE],
                                .offset = (embed_word)(place % KEYED_PAGE) * sizeof(one),
                                .dst = &one,
                                .bytes = sizeof(one)});
    }
    published->size = one.used ? one.text_size : 0ULL;
    published->copy =
        (published->size > 0ULL) ? g_platform_guard->temporary_buf_alloc(published->size, published->owner) : NULL;
    if (published->copy != NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = one.cell,
                                                                     .offset = (embed_word)one.text_at,
                                                                     .dst = published->copy,
                                                                     .bytes = (embed_word)published->size});
    }
}

char *servers_published_alloc(const ServersPathSizeCtx *args)
{
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = args->path, .key_out = key);
    EmitPublished published = {key, EMBED_CALL(keyed_key_adjacent.hash, KeyedKeyAdjacentCfg, .key = key), args->owner,
                               NULL, 0ULL};
    servers_stores_run(emit_published_job, &published);
    *args->mapped_size = (published.copy != NULL) ? published.size : 0ULL;
    return published.copy;
}

// the file's text of each store copied out, as a job of the stores ring
static void emit_stored_job(void *context)
{
    // Explicit cast reads the context as the copy
    EmitStored *const copied = (EmitStored *)context;
    Keyed *const stores[SERVERS_EMIT_STORES] = {&s_servers_published, &s_servers_checked};
    for (unsigned int store = 0u; store < SERVERS_EMIT_STORES; store += 1u)
    {
        copied->sizes[store] = 0ULL;
        // each text stored read out of its cell into the JSON reader's own cell for this call
        const unsigned int place = EMBED_CALL(keyed_key.find_hash, KeyedKeyCfg, .keyed = stores[store],
                                              .key = copied->key, .hash = copied->hash);
        KeyedEntry one = {0};
        if (place != KEYED_NONE)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = stores[store]->page[place / KEYED_PAGE],
                                    .offset = (embed_word)(place % KEYED_PAGE) * sizeof(one),
                                    .dst = &one,
                                    .bytes = sizeof(one)});
        }
        copied->sizes[store] = one.used ? one.text_size : 0ULL;
        copied->stored[store] = (copied->sizes[store] > 0ULL)
                                    ? g_platform_guard->temporary_buf_alloc(copied->sizes[store], g_servers_owner)
                                    : NULL;
        if (copied->stored[store] != NULL)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = one.cell,
                                                                         .offset = (embed_word)one.text_at,
                                                                         .dst = copied->stored[store],
                                                                         .bytes = (embed_word)copied->sizes[store]});
        }
        // the code copies only a text of some size, and thus each copy has a size
        copied->tokens[store] = ((copied->stored[store] != NULL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
                                 (copied->sizes[store] > 0ULL))
                                    ? (EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg,
                                                  .text = copied->stored[store], .size = copied->sizes[store]) +
                                       1u)
                                    : 0u;
        copied->nodes += copied->tokens[store];
        copied->bytes += (copied->tokens[store] != 0u) ? copied->sizes[store] : 0ULL;
        copied->tokens_max = (copied->tokens[store] > copied->tokens_max) ? copied->tokens[store] : copied->tokens_max;
    }
}

static void servers_emit_file(const ServersSinkKeyCtx *args)
{
    const char *uri = args->uri;
    char path[PATH_MAX_LEN];
    if ((args->sink->diagnostics == NULL) ||
        !EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = uri,
                    .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .path_out = path))
    {
        return;
    }
    const unsigned int hash = EMBED_CALL(keyed_key_adjacent.hash, KeyedKeyAdjacentCfg, .key = args->key);
    char displayed[PATH_MAX_LEN];
    VerbaLinea where = {displayed, sizeof(displayed), 0ULL};
    EMBED_CALL(servers_path_err_msg_internal.tree_path, ServersPathErrMsgCtx, .tree = args->sink->tree, .path = path,
               .out = &where);
    const unsigned long long displayed_length = mmgr_line_finish(&where);
    // the file's stored texts, the server's and the checkers', copied out in a job. Also the nodes and bytes of the
    // tree that the code reads them into. That is a node for each token and the bytes of each text, as a tree read
    // whole takes
    EmitStored copied = {args->key, hash, {NULL, NULL}, {0ULL, 0ULL}, {0u, 0u}, 0u, 0u, 0ULL};
    servers_stores_run(emit_stored_job, &copied);
    char *const *const stored = copied.stored;
    const unsigned long long *const sizes = copied.sizes;
    const unsigned int *const tokens = copied.tokens;
    const unsigned int nodes = copied.nodes;
    const unsigned int tokens_max = copied.tokens_max;
    const unsigned long long bytes = copied.bytes;
    // the texts decoded once into one tree of the report's own, each read added to its end
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    CfgJsonToken *const scanned = (tokens_max != 0u)
                                      ? g_platform_guard->temporary_buf_alloc(
                                            (unsigned long long)tokens_max * sizeof(CfgJsonToken), g_servers_owner)
                                      : NULL;
    const int reserved =
        (nodes == 0u) ||
        ((scanned != NULL) && EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = &json,
                                         .nodes_max = nodes, .text_max = bytes, .owner = g_servers_owner));
    unsigned int roots[SERVERS_EMIT_STORES] = {JSON_NONE, JSON_NONE};
    for (unsigned int store = 0u; reserved && (store < SERVERS_EMIT_STORES); store += 1u)
    {
        char quiet[256];
        VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
        roots[store] = (tokens[store] != 0u)
                           ? EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg, .json = &json,
                                        .text = stored[store], .size = sizes[store], .tokens = scanned,
                                        .tokens_max = tokens[store], .err_msg = &ignored)
                           : JSON_NONE;
    }
    g_platform_guard->buf_release(scanned, g_servers_owner);
    for (unsigned int store = 0u; store < SERVERS_EMIT_STORES; store += 1u)
    {
        g_platform_guard->buf_release(stored[store], g_servers_owner);
    }
    // The path of a file URI is whole and below a path's room, and the tree or a mount only shortens it. Thus the shown
    // path is never empty. A reserve that the pool refuses holds no nodes (json_taken.c), and so the tree holds none
    // here
    if (!reserved || (displayed_length == 0ULL)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        // GCOVR_EXCL_START
        if (json.node != NULL)
        {
            g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
            EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
                       .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        }
        // GCOVR_EXCL_STOP
        return;
    }
    // the diagnostics the tree contains at max: the server's and each checker's array
    unsigned int max = EMBED_CALL(emit_array_count, ServersEmitCtx, .json = &json, .array = roots[0]);
    const unsigned int first_checker = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                                                  .node = roots[1], .type = CFG_JSON_OBJECT)
                                           ? json.node[roots[1]].first
                                           : JSON_NONE;
    for (unsigned int id = first_checker; id != JSON_NONE; id = json.node[id].next)
    {
        max += EMBED_CALL(emit_array_count, ServersEmitCtx, .json = &json, .array = id);
    }
    // the diagnostics positioned in a cell of this call, their messages in the tree's texts
    ServerDiagnostic *const items =
        g_platform_guard->temporary_buf_alloc((unsigned long long)max * sizeof(ServerDiagnostic), g_servers_owner);
    unsigned int positioned = 0u;
    if (items != NULL)
    {
        EMBED_CALL(emit_items_position, ServersEmitCtx, .json = &json, .array = roots[0], .filtered = 1,
                   .key = args->key, .uri = uri, .items = items, .capacity = max, .positioned = &positioned);
        for (unsigned int id = first_checker; id != JSON_NONE; id = json.node[id].next)
        {
            EMBED_CALL(emit_items_position, ServersEmitCtx, .json = &json, .array = id, .filtered = 0, .key = args->key,
                       .uri = uri, .items = items, .capacity = max, .positioned = &positioned);
        }
    }
    // the report's cell: its head, its diagnostics with their messages' places, its path, then the messages
    unsigned long long message_bytes = 0ULL;
    for (unsigned int at = 0u; at < positioned; at += 1u)
    {
        message_bytes += items[at].message_length + 1ULL;
    }
    const unsigned long long path_at = SERVER_REPORT_ITEM_AT(positioned);
    const unsigned long long messages_at = path_at + displayed_length + 1ULL;
    const CarcerMovableEntry *const report =
        (items != NULL) ? g_platform_guard->movable_buf_alloc(messages_at + message_bytes, g_servers_owner) : NULL;
    if (report != NULL)
    {
        const ServerReportHead head = {positioned, path_at};
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = report, .offset = 0ULL, .src = &head, .bytes = sizeof(head)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = report, .offset = path_at, .src = displayed, .bytes = displayed_length + 1ULL});
        unsigned long long message_at = messages_at;
        for (unsigned int at = 0u; at < positioned; at += 1u)
        {
            const ServerStoredDiagnostic diagnostic = {items[at].from_line,     items[at].from_col, items[at].to_line,
                                                       items[at].to_col,        items[at].severity, message_at,
                                                       items[at].message_length};
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = report, .offset = SERVER_REPORT_ITEM_AT(at), .src = &diagnostic, .bytes = sizeof(diagnostic)});
            const char zero = '\0';
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = report, .offset = message_at, .src = items[at].message, .bytes = items[at].message_length});
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = report, .offset = message_at + items[at].message_length, .src = &zero, .bytes = 1ULL});
            message_at += items[at].message_length + 1ULL;
        }
    }
    if (report != NULL)
    {
        int taken = 0;
        EMBED_CALL(args->sink->diagnostics, ServerDiagnosticsCfg, .context = args->sink->context, .path = displayed,
                   .item = items, .count = positioned, .report = report, .taken = &taken);
        if (!taken)
        {
            servers_report_release(&(ServersReportCfg){.report = report});
        }
    }
    g_platform_guard->buf_release(items, g_servers_owner);
    if (json.node != NULL)
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json), .node_json_node_pointer = NULL,
                   .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    }
}

void servers_report_release(const ServersReportCfg *args)
{
    if (args->report != NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->report, g_servers_owner);
    }
}

// a file recorded among those whose server reports an attribute, where it does. The code puts its key, then its URI,
// each ended by a 0, on the line that is `context`
static void emit_reporting(const EachKeyedEntryCfg *args)
{
    VerbaLinea *const reporting = args->context;
    static const char s_report[] = "Cannot access attribute \\\"";
    const unsigned long long needle = sizeof(s_report) - 1u;
    // the report looked for at each place of the text, in its cell
    int found = 0;
    for (unsigned long long at = 0ULL; !found && (at + needle <= args->entry.text_size); at += 1ULL)
    {
        found =
            g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                      .offset = (embed_word)(args->entry.text_at + at),
                                                                      .src = s_report,
                                                                      .bytes = (embed_word)needle}) == 0;
    }
    if (found)
    {
        // the key and the URI beside it, each a path's length at max, read out of the cell with their 0
        char key[PATH_MAX_LEN];
        char uri[PATH_MAX_LEN];
        const unsigned long long key_bytes =
            (args->entry.key_size < sizeof(key)) ? (args->entry.key_size + 1ULL) : sizeof(key);
        const unsigned long long uri_bytes =
            (args->entry.adjacent_size < sizeof(uri)) ? (args->entry.adjacent_size + 1ULL) : sizeof(uri);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->entry.cell, .offset = 0u, .dst = key, .bytes = (embed_word)key_bytes});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->entry.cell,
                                                                     .offset = (embed_word)args->entry.key_size + 1u,
                                                                     .dst = uri,
                                                                     .bytes = (embed_word)uri_bytes});
        key[key_bytes - 1ULL] = '\0';
        uri[uri_bytes - 1ULL] = '\0';
        mmgr_line_put_n(reporting, key, key_bytes);
        mmgr_line_put_n(reporting, uri, uri_bytes);
    }
}

// the key and URI of each file that the published diagnostics name, copied into a line of a cell of the temporary
// tier. The call runs as a job of the stores ring
static void emit_reporting_job(void *context)
{
    // Explicit cast reads the context as the line
    VerbaLinea *const line = (VerbaLinea *)context;
    const unsigned long long capacity =
        EMBED_CALL(keyed_table.listed_size, KeyedCfg, .keyed = &s_servers_published) + 1ULL;
    char *const reporting = g_platform_guard->temporary_buf_alloc(capacity, g_servers_owner);
    *line = mmgr_line_over(reporting, capacity);
    EMBED_CALL(keyed_each_table.each, KeyedEachCfg, .keyed = &s_servers_published, .each = emit_reporting,
               .context = line);
}

static void servers_emit_reporting_attributes(const ServersSinkKeyCtx *args)
{
    // the keys and URIs of the files reporting copied out in a job, and each file emitted after it
    VerbaLinea line = {NULL, 0ULL, 0ULL};
    servers_stores_run(emit_reporting_job, &line);
    char *const reporting = line.out;
    const unsigned long long size = mmgr_line_ok(&line) ? line.at : 0ULL;
    for (unsigned long long at = 0ULL; at < size;)
    {
        const char *const key = reporting + at;
        const char *const uri = key + cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}) + 1u;
        EMBED_CALL(servers_sink_key_internal.emit_file, ServersSinkKeyCtx, .key = key, .uri = uri, .sink = args->sink);
        at += cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}) + 1u +
              cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}) + 1u;
    }
    g_platform_guard->buf_release(reporting, g_servers_owner);
}

// A checker's findings stored by file, each file's findings by the checkers' ids in order. Also the
// diagnostics of each file whose findings from that checker changed, passed on whole

typedef struct
{
    unsigned int pair;
    char *uri;
    char *key;
    const char *key_read;
    const char *uri_read;
    const char *id;
    unsigned int items;
    ServersReadState *found;
} ServersFindingsCtx;
// the path of a pair of the findings, and its URI and key, each into a capacity sized for PATH_MAX_LEN. 1, or 0
// where the pair names no path
EMBED_INLINE int findings_file_get(const ServersFindingsCtx *args)
{
    char *uri = args->uri;
    char *key = args->key;
    unsigned long long size = 0ULL;
    const char *const named =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &args->found->json,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                      .json_read = &args->found->json, .array = args->pair, .index = 0u),
                   .length_pointer = &size);
    char path[PATH_MAX_LEN];
    if ((named == NULL) || (size >= sizeof(path)))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = path, .src = named, .bytes = (embed_word)size});
    path[size] = '\0';
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = path, .uri_out = uri);
    EMBED_CALL(lsp_length.key_get, LspLengthCfg, .uri = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .key = key);
    return 1;
}

// the findings `items` of the checker `id` stored for the file of `key` and `uri`. 1 where they changed. The call reads
// the file's entry into a tree with capacity over for the findings copied in, their key, and an object. It makes that
// object where the store has none. Then it writes the entry into a cell of the max that the tree writes to
EMBED_INLINE int findings_append_run(const ServersFindingsCtx *args)
{
    const char *key = args->key_read;
    const unsigned int place =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_servers_checked, .key = key);
    KeyedEntry one = {0};
    if (place != KEYED_NONE)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_servers_checked.page[place / KEYED_PAGE],
                                .offset = (embed_word)(place % KEYED_PAGE) * sizeof(one),
                                .dst = &one,
                                .bytes = sizeof(one)});
    }
    const unsigned long long size = one.used ? one.text_size : 0ULL;
    // the JSON stored read out of its cell into the reader's own cell for this call
    char *const stored =
        one.used ? g_platform_guard->temporary_buf_alloc((size != 0ULL) ? size : 1ULL, g_servers_owner) : NULL;
    if ((stored != NULL) && (size != 0ULL))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = one.cell, .offset = (embed_word)one.text_at, .dst = stored, .bytes = (embed_word)size});
    }
    unsigned int nodes_more = 1u;
    unsigned long long text_more = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = POOL_BYTES}) + 1ULL;
    EMBED_CALL(json_tree_node_nodes.json_extent, JsonTreeNodeNodesCfg, .json_read = &args->found->json,
               .node = args->items, .nodes_pointer = &nodes_more, .text_u64s = &text_more);
    char quiet[256];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    unsigned int entry = JSON_NONE;
    if (stored != NULL)
    {
        entry = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json,
                           .text = stored, .size = size, .nodes_more = nodes_more, .text_more = text_more,
                           .err_msg = &err_msg, .owner = g_servers_owner);
    }
    else if (!EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = &json, .nodes_max = nodes_more,
                         .text_max = text_more, .owner = g_servers_owner))
    {
        return 0;
    }
    g_platform_guard->buf_release(stored, g_servers_owner);
    entry = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json, .node = entry,
                       .type = CFG_JSON_OBJECT)
                ? entry
                : EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = &json, .type = CFG_JSON_OBJECT);
    const unsigned int had = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                        .object = entry, .name = args->id);
    if ((had != JSON_NONE) && EMBED_CALL(json_tree_one.json_same, JsonTreeOneCfg, .json_read = &json, .one = had,
                                         .other_json = &args->found->json, .other = args->items))
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json), .node_json_node_pointer = NULL,
                   .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        return 0;
    }
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = &json, .object = entry, .name = args->id,
               .value = EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .to = &json,
                                   .from = &args->found->json, .node = args->items));
    EMBED_CALL(json_tree_object_name.json_sort, JsonTreeObjectNameCfg, .json = &json, .object = entry);
    const unsigned long long capacity =
        EMBED_CALL(json_tree_node_out.json_write_capacity, JsonTreeNodeOutCfg, .json_read = &json);
    char *const entry_written = g_platform_guard->temporary_buf_alloc(capacity, g_servers_owner);
    VerbaLinea written = mmgr_line_over(entry_written, capacity);
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &json, .node = entry, .out = &written,
               .indent = 0u, .sorted = 1);
    // The tree holds the findings' extent, their id and an object over what the entry had. Thus it never fills
    if (!json.full && mmgr_line_ok(&written)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
    {
        (void)EMBED_CALL(keyed_key_adjacent.put, KeyedKeyAdjacentCfg, .keyed_out = &s_servers_checked, .key = key,
                         .adjacent_value = args->uri_read, .text = written.out, .size_value = written.at);
    }
    g_platform_guard->buf_release(entry_written, g_servers_owner);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json), .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return 1;
}

// One call of findings_append as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersFindingsCtx *args;
    int result;
} CliStoresJobFindingsAppend;

// the job of findings_append, run by the thread that holds the claim of the stores
static void findings_append_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobFindingsAppend *const call = (CliStoresJobFindingsAppend *)context;
    call->result = findings_append_run(call->args);
}

EMBED_INLINE int findings_append(const ServersFindingsCtx *args)
{
    CliStoresJobFindingsAppend call = {args, 0};
    servers_stores_run(findings_append_job, &call);
    return call.result;
}

static void servers_findings_store(const ServersSizeCtx *args)
{
    // the findings read, a tree of this call
    ServersReadState found_record;
    memor.set(&(MemoriaCfg){.dst = &found_record, .val = 0, .bytes = sizeof(found_record)});
    ServersReadState *const found = &found_record;
    EMBED_CALL(servers_read_state_answer_internal.read_state_begin, ServersReadStateAnswerCtx, .read_state = found);
    const unsigned int root = EMBED_CALL(servers_read_state_internal.read, ServersReadStateCtx, .read_state = found,
                                         .text = args->found, .size = args->size);
    const Json *const json = &found->json;
    // the files whose findings changed, in a cell of one place for each file the findings name
    const unsigned int files = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                          .node = root, .type = CFG_JSON_ARRAY)
                                   ? json->node[root].count
                                   : 0u;
    unsigned int *const changed_files =
        (files > 0u)
            ? g_platform_guard->temporary_buf_alloc((unsigned long long)files * sizeof(unsigned int), g_servers_owner)
            : NULL;
    unsigned int changed = 0u;
    char uri[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    for (unsigned int pair = (changed_files != NULL) ? json->node[root].first : JSON_NONE; pair != JSON_NONE;
         pair = json->node[pair].next)
    {
        const unsigned int items = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = pair, .index = 1u);
        if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = items,
                        .type = CFG_JSON_ARRAY) ||
            !EMBED_CALL(findings_file_get, ServersFindingsCtx, .found = found, .pair = pair, .uri = uri, .key = key))
        {
            continue;
        }
        const int put = EMBED_CALL(findings_append, ServersFindingsCtx, .found = found, .key_read = key,
                                   .uri_read = uri, .id = args->id, .items = items);
        if (put || args->always)
        {
            changed_files[changed] = pair;
            changed += 1u;
        }
    }
    for (unsigned int at = 0u; at < changed; at += 1u)
    {
        // a pair goes in the list only where its file read above. Thus the file reads again
        if (/* GCOVR_EXCL_BR_WITHOUT_HIT: 1/2 */ EMBED_CALL(findings_file_get, ServersFindingsCtx, .found = found,
                                                            .pair = changed_files[at], .uri = uri, .key = key))
        {
            EMBED_CALL(servers_sink_key_internal.emit_file, ServersSinkKeyCtx, .key = key, .uri = uri,
                       .sink = args->sink);
        }
    }
    g_platform_guard->buf_release(changed_files, g_servers_owner);
    g_platform_guard->buf_release(found->json.node, mmgr_owner_of_buf(platform_pool_series(), found->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&found->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

// The files that impero reads itself: its build files and JSON by its schema. Its own reading checks
// them. It checks a file as its text is, on a thread of the servers'. A later check of the same file takes the place of
// an earlier one that still goes on. The file gets its findings, changed or the same, as a file that the editor opens
// does.
//
// The reading also checks each such file of the tree as the disk stores it. It passes on a file with no findings only
// where the file had some before, for those to clear.
//
// The call records the names that a build tool gives a file as it checks its text. Thus the reading passes over its
// server's reports of them as undefined. The call makes each job in a cell of its size, and passes it over whole. The
// job writes what it finds through pieces into a cell of the size that it writes to.

// A check of one file: its tree, its path, its key, and its run. Also where its reports go, and its text's size, with
// the text after it
typedef struct
{
    char root[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    unsigned long long run;
    ServersSink sink;
    unsigned long long size;
} CliServersOwnJob;

// A check of the tree: its tree, where its reports go, and how many paths follow it, each with a 0 at its end
typedef struct
{
    char root[PATH_MAX_LEN];
    ServersSink sink;
    unsigned int count;
} CliServersOwnTreeJob;

int servers_own_reads(const ServersPathSizeRootSinkCtx *args)
{
    const char *path = args->path;
    return (EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = path) != 0u) ||
           EMBED_CALL(cli_schema.reads, CliSchemaCfg, .path = path);
}

typedef struct
{
    const char *root;
    const char *path;
    const char *text;
    unsigned long long size;
    VerbaLinea *out;
    const char *key;
    int *written;
    PlatformText *items;
    VerbaLinea *found;
} ServersOwnCtx;
// the diagnostics orior's own reading of the file at `path` finds, written as an array
EMBED_INLINE void own_check(const ServersOwnCtx *args)
{
    const char *root = args->root;
    const char *path = args->path;
    const char *text = args->text;
    unsigned long long size = args->size;
    VerbaLinea *out = args->out;
    if (EMBED_CALL(cli_builds_path.build_type_get, CliBuildsPathCfg, .path = path) != 0u)
    {
        EMBED_CALL(cli_builds_path.build_check, CliBuildsPathCfg, .root = root, .path = path, .text = text,
                   .size = size, .out = out);
        return;
    }
    EMBED_CALL(cli_schema.check, CliSchemaCfg, .root = root, .path = path, .text = text, .size = size, .out = out);
}

// a name a build tool gives a file put on its own line
static void own_name_append(const EachNameSizeCfg *args)
{
    VerbaLinea *const names = args->context;
    mmgr_line_put_n(names, args->name, args->size);
    mmgr_line_ch(names, '\n');
}

// one file checked as its text is, its findings stored and passed on where its run is still the last
static void own_job(const ServersJobCfg *args)
{
    unsigned long long size = args->size;
    const CliServersOwnJob *const own = args->job;
    const char *const text = (const char *)args->job + sizeof(*own);
    if (size < sizeof(*own) + own->size)
    {
        return;
    }
    PlatformText found;
    platform_text_begun(&found, SERVERS_ANSWER, platform_place_g_servers_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_put(&found.line, "[[");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &found.line,
               .text_bytes = (const unsigned char *)own->path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = own->path, .cap = POOL_BYTES}));
    mmgr_line_ch(&found.line, ',');
    EMBED_CALL(own_check, ServersOwnCtx, .root = own->root, .path = own->path, .text = text, .size = own->size,
               .out = &found.line);
    mmgr_line_put(&found.line, "]]");
    if (mmgr_line_ok(&found.line) && EMBED_CALL(servers_key_internal.run_last, ServersKeyCtx, .key = own->key,
                                                .id = SERVERS_OWN, .run_u64 = own->run))
    {
        EMBED_CALL(servers_size_internal.findings_store, ServersSizeCtx, .id = SERVERS_OWN, .found = found.cell,
                   .size = platform_text_size(&found), .always = 1, .sink = &own->sink);
    }
    platform_text_ended(&found);
}

void servers_check_own(const ServersPathSizeRootSinkCtx *args)
{
    unsigned long long size = args->size;
    const ServersSink *sink = args->sink;
    if (!servers_path_size_root_sink_internal.own_reads(args) || (size > SERVERS_LARGEST))
    {
        return;
    }
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = args->path, .key_out = key);
    // each name a part of the file's text, and a break after it
    const unsigned long long capacity = (size * 2ULL) + 1ULL;
    char *const supplied = g_platform_guard->temporary_buf_alloc(capacity, g_servers_owner);
    VerbaLinea names = mmgr_line_over(supplied, capacity);
    EMBED_CALL(cli_builds_path_text.build_input_names, CliBuildsPathTextCfg, .path = args->path, .text = args->text,
               .size = size, .each = own_name_append, .context = &names);
    const int integer = mmgr_line_ok(&names);
    (void)EMBED_CALL(servers_store_put, KeyedKeyAdjacentCfg, .keyed_out = &s_servers_input, .key = key,
                     .adjacent_value = "", .text = integer ? names.out : "", .size_value = integer ? names.at : 0ULL);
    g_platform_guard->buf_release(supplied, g_servers_owner);
    // the job made in a cell of this call's own, then copied into the cell the servers' thread takes it from
    char *const job = g_platform_guard->temporary_buf_alloc(sizeof(CliServersOwnJob) + size, g_servers_owner);
    if (job == NULL)
    {
        return;
    }
    CliServersOwnJob *const own = (CliServersOwnJob *)(void *)job;
    memor.set(&(MemoriaCfg){.dst = own, .val = 0, .bytes = sizeof(*own)});
    VerbaLinea line = mmgr_line_over(own->root, PATH_MAX_LEN);
    mmgr_line_put(&line, args->root);
    (void)mmgr_line_finish(&line);
    line = mmgr_line_over(own->path, PATH_MAX_LEN);
    mmgr_line_put(&line, args->path);
    (void)mmgr_line_finish(&line);
    memor.cpy(&(MemoriaCfg){.dst = own->key, .src = key, .bytes = sizeof(key)});
    own->run = EMBED_CALL(servers_key_internal.run_count, ServersKeyCtx, .key = key, .id = SERVERS_OWN);
    own->sink = *sink;
    own->size = size;
    // a size under SERVERS_LARGEST fits a embed_word
    memor.cpy(&(MemoriaCfg){.dst = job + sizeof(*own), .src = args->text, .bytes = (embed_word)size});
    (void)EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = own_job, .job = job,
                     .size = sizeof(*own) + size);
    g_platform_guard->buf_release(job, g_servers_owner);
}

// whether the file of `key` had findings of orior's own before
EMBED_INLINE int own_had_run(const ServersOwnCtx *args)
{
    const char *key = args->key;
    const unsigned int place =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_servers_checked, .key = key);
    if (place == KEYED_NONE)
    {
        return 0;
    }
    KeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_servers_checked.page[place / KEYED_PAGE],
                            .offset = (embed_word)(place % KEYED_PAGE) * sizeof(one),
                            .dst = &one,
                            .bytes = sizeof(one)});
    const unsigned long long size = one.text_size;
    // the JSON stored read out of its cell into the reader's own cell for this call
    char *const stored = g_platform_guard->temporary_buf_alloc((size != 0ULL) ? size : 1ULL, g_servers_owner);
    if (stored == NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = one.cell, .offset = (embed_word)one.text_at, .dst = stored, .bytes = (embed_word)size});
    unsigned long long at = 0ULL;
    unsigned long long length = 0ULL;
    int had = EMBED_CALL(lsp_body.member, LspBodyCfg, .body = stored, .size_value = size, .name = SERVERS_OWN,
                         .start = &at, .length_pointer = &length);
    if (had)
    {
        const unsigned long long lead =
            EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = stored + at, .size = length);
        had = (lead < length) && (stored[at + lead] == '[');
        if (had)
        {
            const unsigned long long inner =
                lead + 1ULL +
                EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg, .text = stored + at + lead + 1ULL,
                           .size = length - lead - 1ULL);
            had = (inner < length) && (stored[at + inner] != ']');
        }
    }
    g_platform_guard->buf_release(stored, g_servers_owner);
    return had;
}

// One call of own_had as a job of the stores: its arguments, and its result as the job ends
typedef struct
{
    const ServersOwnCtx *args;
    int result;
} CliStoresJobOwnHad;

// the job of own_had, run by the thread that holds the claim of the stores
static void own_had_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliStoresJobOwnHad *const call = (CliStoresJobOwnHad *)context;
    call->result = own_had_run(call->args);
}

EMBED_INLINE int own_had(const ServersOwnCtx *args)
{
    CliStoresJobOwnHad call = {args, 0};
    servers_stores_run(own_had_job, &call);
    return call.result;
}

// the findings of the file at `path` of the tree `root`, read where it lies on the disk. The call writes them on
// `items`, the one line that every file of the tree's job uses. It puts them after those that `found` contains, and
// `*written` tells whether any are there. None where the call could not read it whole, or where it has none and had
// none before
EMBED_INLINE void own_tree_file(const ServersOwnCtx *args)
{
    const char *path = args->path;
    int *written = args->written;
    unsigned long long size = 0ULL;
    const unsigned char *const mapped = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                   .size_pointer = &size, .owner = g_servers_owner);
    if ((mapped == NULL) ||
        !EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = (const char *)mapped, .size = size))
    {
        g_platform_guard->buf_release((void *)(embed_word)mapped, g_servers_owner);
        return;
    }
    platform_text_reset(args->items);
    EMBED_CALL(own_check, ServersOwnCtx, .root = args->root, .path = path, .text = (const char *)mapped, .size = size,
               .out = &args->items->line);
    g_platform_guard->buf_release((void *)(embed_word)mapped, g_servers_owner);
    const int integer = mmgr_line_ok(&args->items->line);
    const int empty = integer && (platform_text_size(args->items) == 2ULL) &&
                      (memor.cmp(&(MemoriaCfg){.src = args->items->cell, .other = "[]", .bytes = 2u}) == 0);
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = path, .key_out = key);
    const int had = EMBED_CALL(own_had, ServersOwnCtx, .key = key);
    if (integer && (!empty || had))
    {
        mmgr_line_put(args->found, *written ? ",[" : "[");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->found,
                   .text_bytes = (const unsigned char *)path,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}));
        mmgr_line_ch(args->found, ',');
        (void)mmgr_line_put_n(args->found, args->items->cell, platform_text_size(args->items));
        mmgr_line_ch(args->found, ']');
        *written = 1;
    }
}

// each file of the tree impero reads itself checked as the disk stores it, its findings stored and passed on
static void own_tree_job(const ServersJobCfg *args)
{
    unsigned long long size = args->size;
    const CliServersOwnTreeJob *const tree = args->job;
    PlatformText found;
    platform_text_begun(&found, SERVERS_FINDINGS, platform_place_g_servers_owner, PLATFORM_TIER_TEMPORARY);
    PlatformText items;
    platform_text_begun(&items, SERVERS_ANSWER, platform_place_g_servers_owner, PLATFORM_TIER_TEMPORARY);
    mmgr_line_ch(&found.line, '[');
    int written = 0;
    unsigned long long at = sizeof(*tree);
    for (unsigned int file = 0u; (file < tree->count) && (at < size); file += 1u)
    {
        const char *const path = (const char *)args->job + at;
        at += cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u;
        EMBED_CALL(own_tree_file, ServersOwnCtx, .root = tree->root, .path = path, .written = &written, .items = &items,
                   .found = &found.line);
    }
    platform_text_ended(&items);
    mmgr_line_ch(&found.line, ']');
    if (mmgr_line_ok(&found.line))
    {
        EMBED_CALL(servers_size_internal.findings_store, ServersSizeCtx, .id = SERVERS_OWN, .found = found.cell,
                   .size = platform_text_size(&found), .always = 0, .sink = &tree->sink);
    }
    platform_text_ended(&found);
}

void servers_check_tree_own(const ServersServersFilesCtx *args)
{
    unsigned int count = args->count;
    const ServersSink *sink = args->sink;
    // the paths counted, then the job made in a cell of their size
    unsigned long long used = sizeof(CliServersOwnTreeJob);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char path[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = args->files[at], .joined = path);
        used += EMBED_CALL(servers_path_size_root_sink_internal.own_reads, ServersPathSizeRootSinkCtx,
                           .path = args->files[at])
                    ? (cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u)
                    : 0u;
    }
    if (used == sizeof(CliServersOwnTreeJob))
    {
        return;
    }
    // the job made in a cell of this call's own, then copied into the cell the servers' thread takes it from
    char *const job = g_platform_guard->temporary_buf_alloc(used, g_servers_owner);
    if (job == NULL)
    {
        return;
    }
    CliServersOwnTreeJob *const tree = (CliServersOwnTreeJob *)(void *)job;
    memor.set(&(MemoriaCfg){.dst = tree, .val = 0, .bytes = sizeof(*tree)});
    VerbaLinea line = mmgr_line_over(tree->root, PATH_MAX_LEN);
    mmgr_line_put(&line, args->root);
    (void)mmgr_line_finish(&line);
    tree->sink = *sink;
    unsigned long long at_byte = sizeof(*tree);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (!EMBED_CALL(servers_path_size_root_sink_internal.own_reads, ServersPathSizeRootSinkCtx,
                        .path = args->files[at]))
        {
            continue;
        }
        char path[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = args->files[at], .joined = path);
        const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u;
        memor.cpy(&(MemoriaCfg){.dst = job + at_byte, .src = path, .bytes = size});
        at_byte += size;
        tree->count += 1u;
    }
    (void)EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = own_tree_job, .job = job, .size = used);
    g_platform_guard->buf_release(job, g_servers_owner);
}

// The checkers that the reader named, by their ids. As the reader names them, the call checks again
// with them each file that the editor has open. It also checks the tree where its check is on. A checker that the
// reader no longer names takes its findings with it.
//
// The call checks one file with each checker named for its language, on a thread of the servers'. It uses the text as
// the editor has it, where the checker reads its input. Where `disk` says that the disk has it, it uses the text as the
// disk stores it. A later run of the same checker over the same file takes the place of an earlier one that still goes
// on.
//
// Last, the call runs over the tree each checker that reads a tree whole.

// the max runs counted
#define CLI_SERVERS_RUNS_MAX 16384u

// A checker's run: the checker, its tree, the file, its key and its run. Also where its reports go, whether the text
// follows, and its size
typedef struct
{
    char id[NAME_MAX_LEN];
    char root[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    unsigned long long run;
    ServersSink sink;
    int has_text;
    unsigned long long size;
} CliServersCheckerJob;

// the runs of each checker on each file, counted by the key of the two, read and written in jobs of the runs ring
static Keyed s_runs = {"checker runs", {NULL}, 0u, CLI_SERVERS_RUNS_MAX};
static JobRing s_runs_jobs = JOB_RING_INIT(s_runs_jobs);

// `run` with `context` run as one job of the runs ring
static void checkers_runs_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_runs_jobs, run, context);
}

typedef struct
{
    const char *key;
    const char *id;
    char *joined;
    unsigned long long capacity;
    const char *path;
    char *into;
} ServersCheckersCtx;
// the key that counts a run: the file's key and the checker's id
EMBED_INLINE void checkers_run_key(const ServersCheckersCtx *args)
{
    VerbaLinea line = {args->joined, args->capacity, 0ULL};
    mmgr_line_put(&line, args->key);
    mmgr_line_ch(&line, '\n');
    mmgr_line_put(&line, args->id);
    (void)mmgr_line_finish(&line);
}

static unsigned long long cli_servers_run_count_run(const ServersKeyCtx *args)
{
    char joined[PATH_MAX_LEN + NAME_MAX_LEN + 2u];
    EMBED_CALL(checkers_run_key, ServersCheckersCtx, .key = args->key, .id = args->id, .joined = joined,
               .capacity = sizeof(joined));
    const unsigned int stored =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_runs, .key = joined);
    unsigned long long run = 0ULL;
    if (stored != KEYED_NONE)
    {
        KeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_runs.page[stored / KEYED_PAGE],
                                .offset = (embed_word)(stored % KEYED_PAGE) * sizeof(one),
                                .dst = &one,
                                .bytes = sizeof(one)});
        if (one.text_size == sizeof(run))
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = one.cell, .offset = (embed_word)one.text_at, .dst = &run, .bytes = sizeof(run)});
        }
    }
    run += 1ULL;
    (void)EMBED_CALL(keyed_key_adjacent.put, KeyedKeyAdjacentCfg, .keyed_out = &s_runs, .key = joined,
                     .adjacent_value = "", .text = (const char *)&run, .size_value = sizeof(run));
    return run;
}

// One call of servers_run_count as a job of the checker_runs: its arguments, and its result as the job ends
typedef struct
{
    const ServersKeyCtx *args;
    unsigned long long result;
} CliCheckerRunsJobServersRunCount;

// the job of servers_run_count, run by the thread that holds the claim of the checker_runs
static void cli_servers_run_count_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCheckerRunsJobServersRunCount *const call = (CliCheckerRunsJobServersRunCount *)context;
    call->result = cli_servers_run_count_run(call->args);
}

static unsigned long long servers_run_count(const ServersKeyCtx *args)
{
    CliCheckerRunsJobServersRunCount call = {args, 0};
    checkers_runs_run(cli_servers_run_count_job, &call);
    return call.result;
}

static int cli_servers_run_last_run(const ServersKeyCtx *args)
{
    char joined[PATH_MAX_LEN + NAME_MAX_LEN + 2u];
    EMBED_CALL(checkers_run_key, ServersCheckersCtx, .key = args->key, .id = args->id, .joined = joined,
               .capacity = sizeof(joined));
    const unsigned int stored =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_runs, .key = joined);
    unsigned long long last = 0ULL;
    if (stored != KEYED_NONE)
    {
        KeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_runs.page[stored / KEYED_PAGE],
                                .offset = (embed_word)(stored % KEYED_PAGE) * sizeof(one),
                                .dst = &one,
                                .bytes = sizeof(one)});
        if (one.text_size == sizeof(last))
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = one.cell, .offset = (embed_word)one.text_at, .dst = &last, .bytes = sizeof(last)});
        }
    }
    return last == args->run_u64;
}

// One call of servers_run_last as a job of the checker_runs: its arguments, and its result as the job ends
typedef struct
{
    const ServersKeyCtx *args;
    int result;
} CliCheckerRunsJobServersRunLast;

// the job of servers_run_last, run by the thread that holds the claim of the checker_runs
static void cli_servers_run_last_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliCheckerRunsJobServersRunLast *const call = (CliCheckerRunsJobServersRunLast *)context;
    call->result = cli_servers_run_last_run(call->args);
}

static int servers_run_last(const ServersKeyCtx *args)
{
    CliCheckerRunsJobServersRunLast call = {args, 0};
    checkers_runs_run(cli_servers_run_last_job, &call);
    return call.result;
}

// one file checked by one checker, its findings written on a line grown to them and stored where
// its run is still the last
static void checkers_file_job(const ServersJobCfg *args)
{
    unsigned long long size = args->size;
    const CliServersCheckerJob *const one = args->job;
    if (size < sizeof(*one) + (one->has_text ? one->size : 0ULL))
    {
        return;
    }
    PlatformText found;
    platform_text_begun(&found, SERVERS_ANSWER, platform_place_g_servers_owner, PLATFORM_TIER_TEMPORARY);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    const char *const text = one->has_text ? (const char *)args->job + sizeof(*one) : NULL;
    const int checked =
        EMBED_CALL(cli_checkers_out.check_file, CliCheckersOutCfg, .id = one->id, .root = one->root, .path = one->path,
                   .text = text, .length = one->size, .out = &found.line, .err_msg = &err_msg);
    if (checked && mmgr_line_ok(&found.line) &&
        EMBED_CALL(servers_key_internal.run_last, ServersKeyCtx, .key = one->key, .id = one->id, .run_u64 = one->run))
    {
        EMBED_CALL(servers_size_internal.findings_store, ServersSizeCtx, .id = one->id, .found = found.cell,
                   .size = platform_text_size(&found), .always = 0, .sink = &one->sink);
    }
    platform_text_ended(&found);
}

// the tree checked whole by one checker, its findings written on a line grown to them and stored
static void checkers_tree_job(const ServersJobCfg *args)
{
    unsigned long long size = args->size;
    const CliServersCheckerJob *const one = args->job;
    if (size < sizeof(*one))
    {
        return;
    }
    PlatformText found;
    platform_text_begun(&found, SERVERS_FINDINGS, platform_place_g_servers_owner, PLATFORM_TIER_TEMPORARY);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    const int checked = EMBED_CALL(cli_checkers_out.check_tree, CliCheckersOutCfg, .id = one->id, .root = one->root,
                                   .out = &found.line, .err_msg = &err_msg);
    if (checked && mmgr_line_ok(&found.line))
    {
        EMBED_CALL(servers_size_internal.findings_store, ServersSizeCtx, .id = one->id, .found = found.cell,
                   .size = platform_text_size(&found), .always = 0, .sink = &one->sink);
    }
    platform_text_ended(&found);
}

// a path copied into a buffer with room for PATH_MAX_LEN
EMBED_INLINE void checkers_path_copy(const ServersCheckersCtx *args)
{
    VerbaLinea line = {args->into, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->path);
    (void)mmgr_line_finish(&line);
}

// the reader's setting that names the checkers: a list of names, or one text of names that commas or white space
// part. Each is a checker's toolchain id or its name in any case. Then the bytes that part two names
#define CLI_SERVERS_CHECKERS_KEY "checkers"
#define CLI_SERVERS_CHECKERS_PARTS ", \t\n\v\f\r"

// What a read of the checkers' setting reads, a cell of the temporary tier of the read. That is the reader's chain, an
// empty chain for a tree, and their layers. Then the checkers named, each by its toolchain's id, and how many
typedef struct
{
    MachineChain reader;
    MachineChain none;
    Layers layers;
    char id[SERVERS_CHECKERS][NAME_MAX_LEN];
    unsigned int count;
} CliServersCheckersRead;

// the checker that `length` bytes of `name` name put once among those read, where one is
static void checkers_named_put(CliServersCheckersRead *read, const char *name, unsigned long long length)
{
    char named[NAME_MAX_LEN];
    char id[NAME_MAX_LEN];
    if ((length == 0ULL) || (length >= sizeof(named)) || (read->count == SERVERS_CHECKERS))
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
static void checkers_names_put(CliServersCheckersRead *read, const char *names, unsigned long long size)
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
static void checkers_own_put(CliServersCheckersRead *read)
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
        if (named != NULL)
        {
            checkers_names_put(read, named, length);
        }
        item = list ? json->node[item].next : JSON_NONE;
    }
}

// the checkers named stored in the servers' table, as a job of the table
static void checkers_named_job(void *context)
{
    // Explicit cast reads the context as the read
    const CliServersCheckersRead *const read = (const CliServersCheckersRead *)context;
    memor.cpy(&(MemoriaCfg){.dst = s_servers.checker, .src = read->id, .bytes = sizeof(read->id)});
    s_servers.checkers = read->count;
}

void servers_checkers_named(void)
{
    CliServersCheckersRead *const read = g_platform_guard->temporary_buf_alloc(sizeof(*read), g_servers_owner);
    if (read == NULL)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = read, .val = 0, .bytes = sizeof(*read)});
    EMBED_CALL(settings_path_table.reader, SettingsPathCfg, .chain = &read->reader);
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &read->none.json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    EMBED_CALL(settings_root.layers, SettingsRootCfg, .reader = &read->reader, .tree = &read->none, .root = "",
               .layers = &read->layers);
    // the setting over the reader's own, else their own settings.json's, else under it
    const char *const over = EMBED_CALL(settings_key.layer, SettingsKeyCfg, .layers_read = &read->layers,
                                        .key = CLI_SERVERS_CHECKERS_KEY, .over = 1);
    if (over != NULL)
    {
        checkers_names_put(read, over, cellul.len(&(CatenaFinitaCfg){.src = over, .cap = POOL_BYTES}));
    }
    else
    {
        checkers_own_put(read);
    }
    const char *const under = ((over == NULL) && (read->count == 0u))
                                  ? EMBED_CALL(settings_key.layer, SettingsKeyCfg, .layers_read = &read->layers,
                                               .key = CLI_SERVERS_CHECKERS_KEY, .over = 0)
                                  : NULL;
    if (under != NULL)
    {
        checkers_names_put(read, under, cellul.len(&(CatenaFinitaCfg){.src = under, .cap = POOL_BYTES}));
    }
    servers_table_run(checkers_named_job, read);
    platform_text_ended(&read->layers.grown);
    g_platform_guard->buf_release(read->reader.json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), read->reader.json.node));
    g_platform_guard->buf_release(read, g_servers_owner);
}

// The checkers named, copied out of the servers' table: each id, and how many
typedef struct
{
    char id[SERVERS_CHECKERS][NAME_MAX_LEN];
    unsigned int count;
} CliServersCheckersCopy;

// the checkers named copied out, as a job of the servers' table
static void checkers_copied_job(void *context)
{
    // Explicit cast reads the context as the copy
    CliServersCheckersCopy *const copy = (CliServersCheckersCopy *)context;
    memor.cpy(&(MemoriaCfg){.dst = copy->id, .src = s_servers.checker, .bytes = sizeof(copy->id)});
    copy->count = s_servers.checkers;
}

void servers_run_checkers(const ServersPathSizeRootSinkCtx *args)
{
    const char *path = args->path;
    unsigned long long size = args->size;
    const ServersSink *sink = args->sink;
    CliServersCheckersCopy named;
    servers_table_run(checkers_copied_job, &named);
    const char (*const id_read)[NAME_MAX_LEN] = named.id;
    const unsigned int ids = named.count;
    char language[NAME_MAX_LEN];
    const int known = (ids != 0u) && EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg,
                                                .path = path, .id_out = language);
    if (!known)
    {
        return;
    }
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_key_internal.key_get, ServersPathKeyCtx, .path = path, .key_out = key);
    for (unsigned int at = 0u; at < ids; at += 1u)
    {
        if (!EMBED_CALL(cli_checkers.checks, CliCheckersCfg, .id = id_read[at], .language = language))
        {
            continue;
        }
        const int input = EMBED_CALL(cli_checkers.reads_input, CliCheckersCfg, .id = id_read[at]);
        if (!args->disk && !input)
        {
            continue;
        }
        // the job made in a cell of this call's own, with the text after it where the checker has it. Then the call
        // copies it into the cell that the servers' thread takes it from
        const int has_text = (args->text != NULL) && (size <= SERVERS_LARGEST);
        const unsigned long long text_size = has_text ? size : 0ULL;
        char *const job =
            g_platform_guard->temporary_buf_alloc(sizeof(CliServersCheckerJob) + text_size, g_servers_owner);
        if (job == NULL)
        {
            continue;
        }
        CliServersCheckerJob *const one = (CliServersCheckerJob *)(void *)job;
        memor.set(&(MemoriaCfg){.dst = one, .val = 0, .bytes = sizeof(*one)});
        memor.cpy(&(MemoriaCfg){.dst = one->id, .src = id_read[at], .bytes = sizeof(one->id)});
        EMBED_CALL(checkers_path_copy, ServersCheckersCtx, .path = args->root, .into = one->root);
        EMBED_CALL(checkers_path_copy, ServersCheckersCtx, .path = path, .into = one->path);
        memor.cpy(&(MemoriaCfg){.dst = one->key, .src = key, .bytes = sizeof(key)});
        one->run = EMBED_CALL(servers_key_internal.run_count, ServersKeyCtx, .key = key, .id = id_read[at]);
        one->sink = *sink;
        one->has_text = has_text;
        one->size = text_size;
        if (has_text)
        {
            // a size under SERVERS_LARGEST fits a embed_word
            memor.cpy(&(MemoriaCfg){.dst = job + sizeof(*one), .src = args->text, .bytes = (embed_word)text_size});
        }
        (void)EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = checkers_file_job, .job = job,
                         .size = sizeof(*one) + text_size);
        g_platform_guard->buf_release(job, g_servers_owner);
    }
}

void servers_check_tree_with_checkers(const ServersServersFilesCtx *args)
{
    const ServersSink *sink = args->sink;
    CliServersCheckersCopy named;
    servers_table_run(checkers_copied_job, &named);
    const char (*const id_read)[NAME_MAX_LEN] = named.id;
    const unsigned int ids = named.count;
    for (unsigned int at = 0u; at < ids; at += 1u)
    {
        if (!EMBED_CALL(cli_checkers.reads_tree, CliCheckersCfg, .id = id_read[at]))
        {
            continue;
        }
        CliServersCheckerJob one;
        memor.set(&(MemoriaCfg){.dst = &one, .val = 0, .bytes = sizeof(one)});
        memor.cpy(&(MemoriaCfg){.dst = one.id, .src = id_read[at], .bytes = sizeof(one.id)});
        EMBED_CALL(checkers_path_copy, ServersCheckersCtx, .path = args->root, .into = one.root);
        one.sink = *sink;
        (void)EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = checkers_tree_job, .job = &one,
                         .size = sizeof(one));
    }
}

// One file of the tree's check. The check passes the file to its server as the disk stores it, and
// queries the server for its diagnostics. Where the server refuses a query, the check waits on it for them, and for any
// that it gives after them. Then the check lets the file go where it still opens it. It does not pass on the empty
// diagnostics that the server gives as the file closes.
//
// A server that gets the tree's slices gets the file a window at a time. The check cuts each window's slice as one walk
// of the file reaches it (servers_slice.c). It gathers the diagnostics on the window's own lines. It passes on the
// file's diagnostics, every window's, once it lets the file go.
//
// The check keeps by their URIs the files that a server has open for the check and not for the editor. The check and
// the editor write to a server about a file only while one of them has the file open. The check keeps what it receives
// apart, each file by its key. It keeps the file whose first diagnostics wake its checker, the file whose diagnostics
// it gathers, and the files that it let go. It reads and writes them in jobs of a ring of its own. No write to a
// server and no wait runs in one, because the thread that reads a server runs those jobs too.

// A file that the check gives its server in slices. It holds its checker, path, URI and key, its server and language,
// and where the reports of the check go. Also whether the check gave a window of it, and whether it could not give one.
// Last, its diagnostics on every window's own lines, a line, and whether the check wrote one
typedef struct
{
    unsigned int checker;
    const char *path;
    const char *uri;
    const char *key;
    const ServersWaiting *one;
    const ServersSink *sink;
    int supplied;
    int stopped;
    PlatformText all;
    int written;
} CliServersCheckSliced;
// the max files open for the check, and let go by it, at once. Also the max servers that refuse a query for a file's
// diagnostics. Last, the bytes that hold a sliced file's diagnostics. The server's reader writes the gathered line
// while the checker copies it. Thus its cell does not move. The window's own line grows to its data
#define CLI_SERVERS_CHECK_OPEN_MAX (1u << 16u)
#define CLI_SERVERS_REFUSED 64u
#define CLI_SERVERS_GATHERED_CAPACITY (4ULL << 20u)

// A checker's wait: whether it waits, the key of the file it waits on, how often a wake came, and its wake. Also
// whether it gathers that file's diagnostics a window of its slices at a time. Last, the diagnostics that its server
// last gave, moved to the file's own lines, a line
typedef struct
{
    int waiting;
    char key[PATH_MAX_LEN];
    unsigned int signals;
    Wake wake;
    int gathering;
    VerbaLinea gathered;
} CliServersWait;

static Keyed s_check_open = {"open checks", {NULL}, 0u, CLI_SERVERS_CHECK_OPEN_MAX};

static Keyed s_letting = {"checks let go", {NULL}, 0u, CLI_SERVERS_CHECK_OPEN_MAX};
static CliServersWait s_wait[SERVERS_CHECKING];

static unsigned long long s_refused[CLI_SERVERS_REFUSED];
static unsigned int s_refusing;

// The jobs that read and write what the check receives, one at a time, on a claim and job ring of their own
static JobRing s_received_jobs = JOB_RING_INIT(s_received_jobs);

// `run` with `context` run as one job of the received ring
static void received_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_received_jobs, run, context);
}

// One change to a checker's wait: the checker, the key of its file, and whether it gathers the file's diagnostics.
// Then the line that it gathers them in, a copy of what it gathered and its size, and whether a wake came
typedef struct
{
    unsigned int checker;
    const char *key;
    int gathering;
    VerbaLinea gathered;
    char *copy;
    unsigned long long size;
    int woken;
} ReceivedWait;

// the checker set to wait on its file, its wakes counted from none and its gather begun where it gathers. The file is
// no more one that it lets go. The call runs as a job of the received ring
static void received_waited_job(void *context)
{
    // Explicit cast reads the context as the change to the wait
    const ReceivedWait *const change = (const ReceivedWait *)context;
    CliServersWait *const wait = &s_wait[change->checker];
    wait->waiting = 1;
    memor.cpy(&(MemoriaCfg){.dst = wait->key,
                            .src = change->key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = change->key, .cap = POOL_BYTES}) + 1u});
    wait->signals = 0u;
    wait->gathering = change->gathering;
    wait->gathered.at = change->gathering ? 0u : wait->gathered.at;
    EMBED_CALL(keyed_key_adjacent.remove, KeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = change->key);
}

// the checker's wait ended, as a job of the received ring. Its gather goes on until its own end
static void received_ended_job(void *context)
{
    // Explicit cast reads the context as the change to the wait
    const ReceivedWait *const change = (const ReceivedWait *)context;
    s_wait[change->checker].waiting = 0;
}

// the checker's gather ended, as a job of the received ring
static void received_ungathered_job(void *context)
{
    // Explicit cast reads the context as the change to the wait
    const ReceivedWait *const change = (const ReceivedWait *)context;
    s_wait[change->checker].gathering = 0;
}

// the line that the checker gathers its file's diagnostics in set to `gathered`, as a job of the received ring
static void received_line_job(void *context)
{
    // Explicit cast reads the context as the change to the wait
    const ReceivedWait *const change = (const ReceivedWait *)context;
    s_wait[change->checker].gathered = change->gathered;
}

// what the checker gathered copied into a cell of the temporary tier, NULL where it gathered none, as a job of the
// received ring. The server's reader may write the line again after the job
static void received_copied_job(void *context)
{
    // Explicit cast reads the context as the change to the wait
    ReceivedWait *const change = (ReceivedWait *)context;
    const VerbaLinea *const gathered = &s_wait[change->checker].gathered;
    change->size = mmgr_line_ok(gathered) ? gathered->at : 0ULL;
    change->copy = (change->size > 0ULL) ? g_platform_guard->temporary_buf_alloc(change->size, g_servers_owner) : NULL;
    if (change->copy != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = change->copy, .src = gathered->out, .bytes = (embed_word)change->size});
    }
}

// whether a wake came to the checker, its wakes counted off where one did, as a job of the received ring
static void received_woken_job(void *context)
{
    // Explicit cast reads the context as the change to the wait
    ReceivedWait *const change = (ReceivedWait *)context;
    change->woken = s_wait[change->checker].signals > 0u;
    s_wait[change->checker].signals = 0u;
}

static int cli_servers_check_open_run(const ServersUriCtx *args)
{
    return EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_check_open, .key = args->uri) !=
           KEYED_NONE;
}

// One call of servers_check_open as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const ServersUriCtx *args;
    int result;
} CliReceivedJobServersCheckOpen;

// the job of servers_check_open, run by the thread that holds the claim of the received
static void cli_servers_check_open_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersCheckOpen *const call = (CliReceivedJobServersCheckOpen *)context;
    call->result = cli_servers_check_open_run(call->args);
}

int servers_check_open(const ServersUriCtx *args)
{
    CliReceivedJobServersCheckOpen call = {args, 0};
    received_run(cli_servers_check_open_job, &call);
    return call.result;
}

static void cli_servers_check_open_set_run(const ServersUriCtx *args)
{
    if (args->open)
    {
        (void)EMBED_CALL(keyed_key_adjacent.put, KeyedKeyAdjacentCfg, .keyed_out = &s_check_open, .key = args->uri,
                         .adjacent_value = "", .text = "", .size_value = 0ULL);
        return;
    }
    EMBED_CALL(keyed_key_adjacent.remove, KeyedKeyAdjacentCfg, .keyed_out = &s_check_open, .key = args->uri);
}

// One call of servers_check_open_set as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const ServersUriCtx *args;
} CliReceivedJobServersCheckOpenSet;

// the job of servers_check_open_set, run by the thread that holds the claim of the received
static void cli_servers_check_open_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliReceivedJobServersCheckOpenSet *const call = (const CliReceivedJobServersCheckOpenSet *)context;
    cli_servers_check_open_set_run(call->args);
}

void servers_check_open_set(const ServersUriCtx *args)
{
    CliReceivedJobServersCheckOpenSet call = {args};
    received_run(cli_servers_check_open_set_job, &call);
}

static void cli_servers_check_open_clear_run(void)
{
    EMBED_CALL(keyed_name.clear, KeyedNameCfg, .keyed_out = &s_check_open);
}

// One call of servers_check_open_clear as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    int ran;
} CliReceivedJobServersCheckOpenClear;

// the job of servers_check_open_clear, run by the thread that holds the claim of the received
static void cli_servers_check_open_clear_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersCheckOpenClear *const call = (CliReceivedJobServersCheckOpenClear *)context;
    call->ran = 1;
    cli_servers_check_open_clear_run();
}

void servers_check_open_clear(void)
{
    CliReceivedJobServersCheckOpenClear call = {0};
    received_run(cli_servers_check_open_clear_job, &call);
}

static void servers_reread_open(const ServersServerCommandCtx *args)
{
    unsigned long long size = 0ULL;
    char *const open =
        EMBED_CALL(lsp_size.open_uris_alloc, LspSizeCfg, .lsp = args->server, .size = &size, .owner = g_servers_owner);
    for (unsigned long long at = 0ULL; (open != NULL) && (at < size);
         at += cellul.len(&(CatenaFinitaCfg){.src = open + at, .cap = POOL_BYTES}) + 1u)
    {
        const char *const uri = open + at;
        char path[PATH_MAX_LEN];
        if (!EMBED_CALL(servers_uri_internal.check_open, ServersUriCtx, .uri = uri) &&
            EMBED_CALL(lsp_length_uri.path_get, LspLengthUriCfg, .uri = uri,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .path_out = path))
        {
            char quiet[256];
            VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
            (void)EMBED_CALL(lsp_err_msg_text.read_again, LspErrMsgTextCfg, .lsp = args->server, .path = path,
                             .err_msg = &ignored);
        }
    }
    g_platform_guard->buf_release(open, g_servers_owner);
}

static void cli_servers_let_go_clear_run(const ServersKeyCheckerCtx *args)
{
    EMBED_CALL(keyed_key_adjacent.remove, KeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = args->key);
}

// One call of servers_let_go_clear as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const ServersKeyCheckerCtx *args;
} CliReceivedJobServersLetGoClear;

// the job of servers_let_go_clear, run by the thread that holds the claim of the received
static void cli_servers_let_go_clear_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliReceivedJobServersLetGoClear *const call = (const CliReceivedJobServersLetGoClear *)context;
    cli_servers_let_go_clear_run(call->args);
}

static void servers_let_go_clear(const ServersKeyCheckerCtx *args)
{
    CliReceivedJobServersLetGoClear call = {args};
    received_run(cli_servers_let_go_clear_job, &call);
}

static void cli_servers_wake_run(const ServersKeyCheckerCtx *args)
{
    for (unsigned int at = 0u; at < SERVERS_CHECKING; at += 1u)
    {
        if (s_wait[at].waiting &&
            (cellul.eq(&(CatenaFinitaCfg){.src = s_wait[at].key, .other = args->key, .cap = POOL_BYTES})))
        {
            s_wait[at].signals += 1u;
            EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wait[at].wake);
        }
    }
}

// One call of servers_wake as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const ServersKeyCheckerCtx *args;
} CliReceivedJobServersWake;

// the job of servers_wake, run by the thread that holds the claim of the received
static void cli_servers_wake_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliReceivedJobServersWake *const call = (const CliReceivedJobServersWake *)context;
    cli_servers_wake_run(call->args);
}

static void servers_wake(const ServersKeyCheckerCtx *args)
{
    CliReceivedJobServersWake call = {args};
    received_run(cli_servers_wake_job, &call);
}

static int cli_servers_gather_run(const ServersSizeKeyCtx *args)
{
    int gathered = 0;
    for (unsigned int at = 0u; at < SERVERS_CHECKING; at += 1u)
    {
        if (s_wait[at].gathering &&
            (cellul.eq(&(CatenaFinitaCfg){.src = s_wait[at].key, .other = args->key, .cap = POOL_BYTES})))
        {
            s_wait[at].gathered.at = 0u;
            // the diagnostics of one slice are below 2^32 bytes
            mmgr_line_put_n(&s_wait[at].gathered, args->all, (embed_word)args->size);
            s_wait[at].signals += 1u;
            EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wait[at].wake);
            gathered = 1;
        }
    }
    return gathered;
}

// One call of servers_gather as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const ServersSizeKeyCtx *args;
    int result;
} CliReceivedJobServersGather;

// the job of servers_gather, run by the thread that holds the claim of the received
static void cli_servers_gather_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersGather *const call = (CliReceivedJobServersGather *)context;
    call->result = cli_servers_gather_run(call->args);
}

static int servers_gather(const ServersSizeKeyCtx *args)
{
    CliReceivedJobServersGather call = {args, 0};
    received_run(cli_servers_gather_job, &call);
    return call.result;
}

static void cli_servers_gathering_end_run(const ServersKeyCheckerCtx *args)
{
    for (unsigned int at = 0u; at < SERVERS_CHECKING; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = s_wait[at].key, .other = args->key, .cap = POOL_BYTES}))
        {
            s_wait[at].gathering = 0;
        }
    }
}

// One call of servers_gathering_end as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const ServersKeyCheckerCtx *args;
} CliReceivedJobServersGatheringEnd;

// the job of servers_gathering_end, run by the thread that holds the claim of the received
static void cli_servers_gathering_end_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliReceivedJobServersGatheringEnd *const call = (const CliReceivedJobServersGatheringEnd *)context;
    cli_servers_gathering_end_run(call->args);
}

static void servers_gathering_end(const ServersKeyCheckerCtx *args)
{
    CliReceivedJobServersGatheringEnd call = {args};
    received_run(cli_servers_gathering_end_job, &call);
}

static int cli_servers_letting_go_run(const ServersKeyCheckerCtx *args)
{
    const int letting =
        EMBED_CALL(keyed_key_adjacent.find, KeyedKeyAdjacentCfg, .keyed = &s_letting, .key = args->key) != KEYED_NONE;
    EMBED_CALL(keyed_key_adjacent.remove, KeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = args->key);
    return letting;
}

// One call of servers_letting_go as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const ServersKeyCheckerCtx *args;
    int result;
} CliReceivedJobServersLettingGo;

// the job of servers_letting_go, run by the thread that holds the claim of the received
static void cli_servers_letting_go_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersLettingGo *const call = (CliReceivedJobServersLettingGo *)context;
    call->result = cli_servers_letting_go_run(call->args);
}

static int servers_letting_go(const ServersKeyCheckerCtx *args)
{
    CliReceivedJobServersLettingGo call = {args, 0};
    received_run(cli_servers_letting_go_job, &call);
    return call.result;
}

static int cli_servers_was_wake_run(const ServersKeyCheckerCtx *args)
{
    const int woken = s_wait[args->checker].signals > 0u;
    s_wait[args->checker].signals = 0u;
    s_wait[args->checker].waiting = 0;
    return woken;
}

// One call of servers_was_wake as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const ServersKeyCheckerCtx *args;
    int result;
} CliReceivedJobServersWasWake;

// the job of servers_was_wake, run by the thread that holds the claim of the received
static void cli_servers_was_wake_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobServersWasWake *const call = (CliReceivedJobServersWasWake *)context;
    call->result = cli_servers_was_wake_run(call->args);
}

static int servers_was_wake(const ServersKeyCheckerCtx *args)
{
    CliReceivedJobServersWasWake call = {args, 0};
    received_run(cli_servers_was_wake_job, &call);
    return call.result;
}

static void cli_servers_let_go_get_run(const ServersKeyCheckerCtx *args)
{
    (void)EMBED_CALL(keyed_key_adjacent.put, KeyedKeyAdjacentCfg, .keyed_out = &s_letting, .key = args->key,
                     .adjacent_value = "", .text = "", .size_value = 0ULL);
}

// One call of servers_let_go_get as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const ServersKeyCheckerCtx *args;
} CliReceivedJobServersLetGoGet;

// the job of servers_let_go_get, run by the thread that holds the claim of the received
static void cli_servers_let_go_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliReceivedJobServersLetGoGet *const call = (const CliReceivedJobServersLetGoGet *)context;
    cli_servers_let_go_get_run(call->args);
}

static void servers_let_go_get(const ServersKeyCheckerCtx *args)
{
    CliReceivedJobServersLetGoGet call = {args};
    received_run(cli_servers_let_go_get_job, &call);
}

typedef struct
{
    unsigned int checker;
    unsigned long long milliseconds;
    unsigned long long pid;
    int record;
    const char *path;
    const char *uri;
    const char *key;
    const ServersWaiting *one;
    const char *text;
    unsigned long long size;
    const ServersSink *sink;
    CliServersCheckSliced *sliced;
    const char *gathered;
    unsigned int first;
    unsigned int last;
} ServersCheckOneCtx;
// whether the checker `checker` was woken within `milliseconds`, its wakes counted off. Each look at its wakes runs in
// a job of the received ring, and the wait outside it
EMBED_INLINE int check_one_woken_within(const ServersCheckOneCtx *args)
{
    unsigned long long milliseconds = args->milliseconds;
    const unsigned long long until = clock_milliseconds() + milliseconds;
    ReceivedWait look = {args->checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    // the call reads the wake before each look. Thus a wake that comes between the two ends the wait at once
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_wait[args->checker].wake);
        received_run(received_woken_job, &look);
        const unsigned long long now = clock_milliseconds();
        if (look.woken || (now >= until))
        {
            return look.woken;
        }
        (void)EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &s_wait[args->checker].wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
}

// the checker waited on its server to give a file's diagnostics, and for any it gives after them
EMBED_INLINE void check_one_wait(const ServersCheckOneCtx *args)
{
    if (EMBED_CALL(check_one_woken_within, ServersCheckOneCtx, .checker = args->checker,
                   .milliseconds = SERVERS_PATIENCE))
    {
        while (EMBED_CALL(check_one_woken_within, ServersCheckOneCtx, .checker = args->checker,
                          .milliseconds = SERVERS_QUIET))
        {
            // a wake inside the quiet starts the quiet again
        }
    }
}

// whether the server of process `pid` refused a query for a file's diagnostics. With `record`, the call adds it to the
// servers that refuse
EMBED_INLINE int check_one_reject_run(const ServersCheckOneCtx *args)
{
    int refused = 0;
    unsigned int at = 0u;
    while (!refused && (at < s_refusing))
    {
        refused = (s_refused[at] == args->pid);
        at += 1u;
    }
    if (args->record && !refused && (s_refusing < CLI_SERVERS_REFUSED))
    {
        s_refused[s_refusing] = args->pid;
        s_refusing += 1u;
    }
    return refused;
}

// One call of check_one_reject as a job of the received: its arguments, and its result as the job ends
typedef struct
{
    const ServersCheckOneCtx *args;
    int result;
} CliReceivedJobCheckOneReject;

// the job of check_one_reject, run by the thread that holds the claim of the received
static void check_one_reject_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliReceivedJobCheckOneReject *const call = (CliReceivedJobCheckOneReject *)context;
    call->result = check_one_reject_run(call->args);
}

EMBED_INLINE int check_one_reject(const ServersCheckOneCtx *args)
{
    CliReceivedJobCheckOneReject call = {args, 0};
    received_run(check_one_reject_job, &call);
    return call.result;
}

// the file passed to its server as the disk stores it, `size` bytes of `text`. 1, or 0 where the editor has it open or
// the call could not give it
EMBED_INLINE int check_one_free(const ServersCheckOneCtx *args)
{
    const char *path = args->path;
    const char *uri = args->uri;
    const char *key = args->key;
    const char *text = args->text;
    const int open = EMBED_CALL(lsp_path_out.has, LspPathOutCfg, .lsp = args->one->server, .path = path);
    if (open && !EMBED_CALL(servers_uri_internal.check_open, ServersUriCtx, .uri = uri))
    {
        return 0;
    }
    ReceivedWait waited = {args->checker, key, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_waited_job, &waited);
    EMBED_CALL(servers_uri_internal.check_open_set, ServersUriCtx, .uri = uri, .open = 1);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    const int sent =
        open ? EMBED_CALL(lsp_err_msg_text.change, LspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                          .text = text, .length = args->size, .err_msg = &err_msg)
             : EMBED_CALL(lsp_err_msg_text.open, LspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                          .language_id = args->one->id, .text = text, .length = args->size, .err_msg = &err_msg);
    if (!sent)
    {
        EMBED_CALL(servers_uri_internal.check_open_set, ServersUriCtx, .uri = uri, .open = 0);
        ReceivedWait ended = {args->checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
        received_run(received_ended_job, &ended);
    }
    return sent;
}

// the server queried for the diagnostics of the file at `path`. The call keeps and passes on those that it gives whole.
// For a file that the server gets in slices, the call moves them to the file's own lines and gathers them with the
// window's. Where the server refuses a query, the call waits on it to give them
static void check_one_request(const ServersCheckOneCtx *args)
{
    const char *path = args->path;
    const char *uri = args->uri;
    const char *key = args->key;
    const ServersSink *sink = args->sink;
    const unsigned long long pid = EMBED_CALL(lsp_size_type.pid, LspSizeTypeCfg, .lsp_read = args->one->server);
    if (EMBED_CALL(check_one_reject, ServersCheckOneCtx, .pid = pid, .record = 0))
    {
        check_one_wait(args);
        return;
    }
    char params_text[SERVERS_PARAMS];
    VerbaLinea params = {params_text, sizeof(params_text), 0ULL};
    mmgr_line_put(&params, "{\"textDocument\":{\"uri\":");
    EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &params, .text = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}));
    mmgr_line_put(&params, "}}");
    LspAnswer reply;
    char why[1024];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!EMBED_CALL(servers_err_msg_internal.request, ServersErrMsgCtx, .server = args->one->server,
                    .method = "textDocument/diagnostic", .params = &params, .wait = SERVERS_PATIENCE, .answer = &reply,
                    .err_msg = &err_msg))
    {
        // a server that did not answer in the wait stays, and a refusal rejects it
        if (!reply.timed_out)
        {
            (void)EMBED_CALL(check_one_reject, ServersCheckOneCtx, .pid = pid, .record = 1);
            check_one_wait(args);
        }
        return;
    }
    const char *const answer = reply.text;
    const unsigned long long size = reply.size;
    unsigned long long type_at = 0ULL;
    unsigned long long type_length = 0ULL;
    unsigned long long items_at = 0ULL;
    unsigned long long items_length = 0ULL;
    char type[16];
    if (!EMBED_CALL(lsp_body.member, LspBodyCfg, .body = answer, .size_value = size, .name = "type", .start = &type_at,
                    .length_pointer = &type_length) ||
        !EMBED_CALL(lsp_capacity.string, LspCapacityCfg, .text = answer + type_at, .length = type_length,
                    .out_capacity = type, .capacity = sizeof(type)) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "full", .cap = POOL_BYTES})))
    {
        g_platform_guard->buf_release(reply.message, g_servers_owner);
        return;
    }
    const int has_items = EMBED_CALL(lsp_body.member, LspBodyCfg, .body = answer, .size_value = size, .name = "items",
                                     .start = &items_at, .length_pointer = &items_length) &&
                          (answer[items_at + EMBED_CALL(text_size_from_u_64s.lead, TextSizeFromU64sCfg,
                                                        .text = answer + items_at, .size = items_length)] == '[');
    const char *const items = has_items ? answer + items_at : "[]";
    const unsigned long long items_size = has_items ? items_length : 2ULL;
    if (EMBED_CALL(servers_path_lsp_internal.slice, ServersPathLspCtx, .path = path))
    {
        unsigned long long mapped_size = 0ULL;
        char *const mapped = EMBED_CALL(servers_path_size_internal.slice_diagnostics, ServersPathSizeCtx, .path = path,
                                        .params_text = "{}", .params_size = 2ULL, .all = items, .size = items_size,
                                        .mapped_size = &mapped_size, .owner = g_servers_owner);
        if (mapped != NULL)
        {
            (void)EMBED_CALL(servers_size_key_internal.gather, ServersSizeKeyCtx, .key = key, .all = mapped,
                             .size = mapped_size);
        }
        g_platform_guard->buf_release(mapped, g_servers_owner);
        g_platform_guard->buf_release(reply.message, g_servers_owner);
        return;
    }
    (void)EMBED_CALL(servers_store_put, KeyedKeyAdjacentCfg, .keyed_out = &s_servers_published, .key = key,
                     .adjacent_value = uri, .text = items, .size_value = items_size);
    g_platform_guard->buf_release(reply.message, g_servers_owner);
    EMBED_CALL(servers_sink_key_internal.emit_file, ServersSinkKeyCtx, .key = key, .uri = uri, .sink = sink);
}

// the diagnostics `gathered`, `size` bytes, those on the lines `first` to `last` put after those the file has
EMBED_INLINE void check_one_window_save(const ServersCheckOneCtx *args)
{
    unsigned long long size = args->size;
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char quiet[256];
    VerbaLinea ignored = {quiet, sizeof(quiet), 0ULL};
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
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json), .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
}

// a window of the file that its server gets as its slice `cut`. The call queries the server or waits on it for its
// diagnostics, and saves those on the window's own lines. 1 to cut the next, 0 where the editor took the file or the
// call could not give it
static int check_one_window(const ServersWindowCfg *args)
{
    const ServersCut *cut = args->cut;
    unsigned int first = args->first;
    unsigned int last = args->last;
    CliServersCheckSliced *const sliced = (CliServersCheckSliced *)args->context;
    const unsigned int checker = sliced->checker;
    const int open = EMBED_CALL(lsp_path_out.has, LspPathOutCfg, .lsp = sliced->one->server, .path = sliced->path);
    if (open && !EMBED_CALL(servers_uri_internal.check_open, ServersUriCtx, .uri = sliced->uri))
    {
        sliced->stopped = 1;
        return 0;
    }
    ReceivedWait waited = {checker, sliced->key, 1, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_waited_job, &waited);
    EMBED_CALL(servers_uri_internal.check_open_set, ServersUriCtx, .uri = sliced->uri, .open = 1);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    const int sent =
        EMBED_CALL(servers_err_msg_server_internal.cut_send, ServersErrMsgServerCtx, .server = sliced->one->server,
                   .id = open ? NULL : sliced->one->id, .cut = cut, .err_msg = &err_msg);
    if (!sent && !open)
    {
        EMBED_CALL(servers_uri_internal.check_open_set, ServersUriCtx, .uri = sliced->uri, .open = 0);
    }
    if (!sent)
    {
        sliced->stopped = 1;
        return 0;
    }
    sliced->supplied = 1;
    EMBED_CALL(check_one_request, ServersCheckOneCtx, .checker = checker, .path = sliced->path, .uri = sliced->uri,
               .key = sliced->key, .one = sliced->one, .sink = sliced->sink);
    // the window's diagnostics taken from the wait, as the thread that reads the server may write them again
    ReceivedWait copied = {checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_copied_job, &copied);
    char *const gathered = copied.copy;
    const unsigned long long size = copied.size;
    if (gathered != NULL)
    {
        EMBED_CALL(check_one_window_save, ServersCheckOneCtx, .sliced = sliced, .gathered = gathered, .size = size,
                   .first = first, .last = last);
    }
    g_platform_guard->buf_release(gathered, g_servers_owner);
    return 1;
}

// one file checked by the checker `checker` a window of its slices at a time, its `size` bytes of `text` as the disk
// stores them. Then the call lets it go where the check still opens it. It keeps and passes on its diagnostics, every
// window's
EMBED_INLINE void check_one_slice(const ServersCheckOneCtx *args)
{
    const char *path = args->path;
    const char *uri = args->uri;
    const char *key = args->key;
    const char *text = args->text;
    unsigned long long size = args->size;
    const ServersSink *sink = args->sink;
    CliServersCheckSliced sliced = {args->checker, path, uri, key, args->one, sink, 0, 0, {NULL}, 0};
    char *const gathered_cell = g_platform_guard->temporary_buf_alloc(CLI_SERVERS_GATHERED_CAPACITY, g_servers_owner);
    ReceivedWait lined = {args->checker, NULL, 0, mmgr_line_over(gathered_cell, CLI_SERVERS_GATHERED_CAPACITY),
                          NULL,          0ULL, 0};
    received_run(received_ungathered_job, &lined);
    received_run(received_line_job, &lined);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    platform_text_begun(&sliced.all, CLI_SERVERS_GATHERED_CAPACITY, platform_place_g_servers_owner,
                        PLATFORM_TIER_TEMPORARY);
    const int made = (gathered_cell != NULL) && (sliced.all.cell != NULL);
    mmgr_line_ch(&sliced.all.line, '[');
    // the call keeps the server while it slices the file, from its first window until the call lets the file go
    EMBED_CALL(servers_internal.request_begin, ServersCtx, .server_read = args->one->server);
    const int cut = made && EMBED_CALL(servers_path_size_root_err_msg_internal.slices_cut, ServersPathSizeRootErrMsgCtx,
                                       .root = sink->tree, .path = path, .text = text, .size = size,
                                       .window = check_one_window, .context = &sliced, .err_msg = &err_msg);
    // the call lets the file go before its gather ends. Thus the call drops the empty diagnostics that its server gives
    // as the file closes
    const int ours = EMBED_CALL(servers_uri_internal.check_open, ServersUriCtx, .uri = uri);
    const int editors = !ours && EMBED_CALL(lsp_path_out.has, LspPathOutCfg, .lsp = args->one->server, .path = path);
    EMBED_CALL(servers_uri_internal.check_open_set, ServersUriCtx, .uri = uri, .open = 0);
    ReceivedWait ended = {args->checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_ended_job, &ended);
    if (ours)
    {
        EMBED_CALL(servers_key_checker_internal.let_go_get, ServersKeyCheckerCtx, .key = key);
    }
    if (ours)
    {
        (void)EMBED_CALL(lsp_err_msg_text.close, LspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                         .err_msg = &err_msg);
        EMBED_CALL(servers_path_lsp_internal.slice_close, ServersPathLspCtx, .path = path);
    }
    ReceivedWait ungathered = {args->checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_ungathered_job, &ungathered);
    EMBED_CALL(servers_internal.request_end, ServersCtx, .server_read = args->one->server);
    mmgr_line_ch(&sliced.all.line, ']');
    if (cut && !sliced.stopped && !editors && mmgr_line_ok(&sliced.all.line))
    {
        (void)EMBED_CALL(servers_store_put, KeyedKeyAdjacentCfg, .keyed_out = &s_servers_published, .key = key,
                         .adjacent_value = uri, .text = sliced.all.cell, .size_value = platform_text_size(&sliced.all));
        EMBED_CALL(servers_sink_key_internal.emit_file, ServersSinkKeyCtx, .key = key, .uri = uri, .sink = sink);
    }
    platform_text_ended(&sliced.all);
    // the wait's line set to none in a job before its cell goes back, so that no reader writes into the cell after
    ReceivedWait unlined = {args->checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_line_job, &unlined);
    g_platform_guard->buf_release(gathered_cell, g_servers_owner);
}

// one file checked by the checker `checker`, its `size` bytes of `text` as the disk stores them. Where `text` is NULL,
// the call could not read it whole, and the check lets it go
EMBED_INLINE void check_one_run(const ServersCheckOneCtx *args)
{
    const char *path = args->path;
    const char *text = args->text;
    unsigned long long size = args->size;
    char uri[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    EMBED_CALL(servers_path_uri_internal.uri_get, ServersPathUriCtx, .path = path, .uri_out = uri);
    EMBED_CALL(lsp_length.key_get, LspLengthCfg, .uri = uri,
               .length = cellul.len(&(CatenaFinitaCfg){.src = uri, .cap = POOL_BYTES}), .key = key);
    char quiet[1024];
    VerbaLinea err_msg = {quiet, sizeof(quiet), 0ULL};
    if ((text == NULL) || (size > SERVERS_LARGEST) ||
        !EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = text, .size = size))
    {
        if (EMBED_CALL(servers_uri_internal.check_open, ServersUriCtx, .uri = uri))
        {
            EMBED_CALL(servers_uri_internal.check_open_set, ServersUriCtx, .uri = uri, .open = 0);
            (void)EMBED_CALL(lsp_err_msg_text.close, LspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                             .err_msg = &err_msg);
        }
        return;
    }
    if (EMBED_CALL(servers_internal.slicing, ServersCtx, .server_read = args->one->server))
    {
        EMBED_CALL(check_one_slice, ServersCheckOneCtx, .checker = args->checker, .path = path, .uri = uri, .key = key,
                   .text = text, .size = size, .one = args->one, .sink = args->sink);
        return;
    }
    if (!EMBED_CALL(check_one_free, ServersCheckOneCtx, .checker = args->checker, .path = path, .uri = uri, .key = key,
                    .one = args->one, .text = text, .size = size))
    {
        return;
    }
    EMBED_CALL(check_one_request, ServersCheckOneCtx, .checker = args->checker, .path = path, .uri = uri, .key = key,
               .one = args->one, .sink = args->sink);
    const int ours = EMBED_CALL(servers_uri_internal.check_open, ServersUriCtx, .uri = uri);
    EMBED_CALL(servers_uri_internal.check_open_set, ServersUriCtx, .uri = uri, .open = 0);
    ReceivedWait ended = {args->checker, NULL, 0, {NULL, 0u, 0u}, NULL, 0ULL, 0};
    received_run(received_ended_job, &ended);
    if (ours)
    {
        EMBED_CALL(servers_key_checker_internal.let_go_get, ServersKeyCheckerCtx, .key = key);
    }
    if (ours)
    {
        (void)EMBED_CALL(lsp_err_msg_text.close, LspErrMsgTextCfg, .lsp = args->one->server, .path = path,
                         .err_msg = &err_msg);
    }
}

void servers_check_one(const ServersPathSinkCtx *args)
{
    // the call reads the file where it lies, for as long as the check goes on
    unsigned long long size = 0ULL;
    const unsigned char *const mapped = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->path,
                                                   .size_pointer = &size, .owner = g_servers_owner);
    EMBED_CALL(check_one_run, ServersCheckOneCtx, .checker = args->checker, .path = args->path,
               .text = (const char *)mapped, .size = size, .one = args->one_servers_waiting_pointer,
               .sink = args->sink);
    g_platform_guard->buf_release((void *)(embed_word)mapped, g_servers_owner);
}

// The language servers that script plugins bring. A plugin's `server` in its plugin.json names its
// `program`, found by the toolchain that `toolchain` names. It also names the `args` that it starts with. `{folder}` in
// one, and in the options, stands for the folder where the toolchain found the program. Then come the `languages` it
// serves, `*` every one. Last, in `ids`, the protocol's name of a language where it is not orior's.
//
// The window starts one as it starts its plugin, at the tree's top, with the options that the plugin gives. It stops it
// as it stops the plugin. As it starts, the server gets every file of its languages that the editor has open. After
// that it gets each file that the editor opens, changes and closes.
//
// The store keeps its diagnostics as a checker's findings under the plugin's id. What else it sends goes to the window
// as the event `plugin-server`, `{plugin, method, params, request}`. Here `request` is the id of a request that waits
// until the plugin answers it, null for a notification.

// A plugin's server that runs: whether its place is in use, its plugin's id, and the server. Also the languages it
// serves and the protocol's name of each, and where what it sends goes
typedef struct
{
    int used;
    char id[NAME_MAX_LEN];
    Lsp *lsp;
    char language[SERVERS_LANGUAGES][NAME_MAX_LEN];
    char named[SERVERS_LANGUAGES][NAME_MAX_LEN];
    unsigned int languages;
    ServersSink sink;
} CliPluginServer;
// What the editor does to a file, sent to each plugin server: the file, and its language where it opens. Also its text
// and its size where it opens or changes, and whether it closes
typedef struct
{
    const char *path;
    const char *language;
    const char *text;
    unsigned long long size;
    int closes;
} CliPluginsChange;
// the max plugins whose servers run at once
#define CLI_SERVERS_PLUGINS 8u

// the places of the plugins' servers, each read and written in a job of the plugins ring. A place in use with no
// server is one whose start goes on
static CliPluginServer s_plugin[CLI_SERVERS_PLUGINS];

// The jobs that reach the places, one at a time, on a claim and job ring of their own
static JobRing s_plugins_jobs = JOB_RING_INIT(s_plugins_jobs);

// `run` with `context` run as one job of the plugins ring
static void cli_plugins_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_plugins_jobs, run, context);
}

// A look at the place of a plugin's server: the plugin's id, its place, and the server there
typedef struct
{
    const char *id;
    unsigned int at;
    Lsp *lsp;
} PluginsLook;

// What a plugin's start reads: its id, its plugin.json read into a tree, and that plugin.json's root there
typedef struct
{
    const char *id;
    Json json;
    unsigned int root;
} CliPluginRead;

typedef struct
{
    const char *id;
    const CliPluginServer *plugin;
    const char *language;
    const char *params;
    unsigned long long size;
    const ServersSink *sink;
    const char *method;
    const char *request;
    const Json *json;
    unsigned int server;
    CliPluginServer *plugin_out;
    const CliPluginsChange *change;
} ServersPluginsCtx;
// the place of the server of plugin `id`, one that runs or starts, or CLI_SERVERS_PLUGINS where it has none. The
// call runs in a job of the plugins ring
EMBED_INLINE unsigned int plugins_position(const ServersPluginsCtx *args)
{
    unsigned int at = 0u;
    while ((at < CLI_SERVERS_PLUGINS) &&
           !(s_plugin[at].used &&
             cellul.eq(&(CatenaFinitaCfg){.src = s_plugin[at].id, .other = args->id, .cap = NAME_MAX_LEN})))
    {
        at += 1u;
    }
    return at;
}

// the protocol's name of `language` for the plugin's server. It is its own where the server serves `*`, every language,
// and `ids` names no other for it. NULL where it does not serve it
EMBED_INLINE const char *plugins_by_name(const ServersPluginsCtx *args)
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
    return every ? args->language : NULL;
}

// What a plugin's server sends unprompted. Its diagnostics go to the servers' own receiver, and the servers store them.
// Each other message goes to the window as the event `plugin-server`. A request's answer waits until the plugin
// answers it through servers_plugin_answer
static void plugins_recv(const LspRecvCfg *args)
{
    CliPluginServer *const plugin = (CliPluginServer *)args->context;
    if (cellul.eq(
            &(CatenaFinitaCfg){.src = args->method, .other = "textDocument/publishDiagnostics", .cap = POOL_BYTES}))
    {
        servers_recv(&(LspRecvCfg){.context = &plugin->sink,
                                   .method = args->method,
                                   .params = args->params,
                                   .size = args->size,
                                   .answer = args->answer});
        return;
    }
    char request[64];
    const int later = EMBED_CALL(servers_lsp.answer_later, LspCfg, .id = request, .capacity = sizeof(request));
    const unsigned long long capacity = args->size + 512ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(capacity, g_servers_owner);
    VerbaLinea event = mmgr_line_over(text, (text != NULL) ? capacity : 0ULL);
    mmgr_line_put(&event, "{\"plugin\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &event,
               .text_bytes = (const unsigned char *)plugin->id,
               .length = cellul.len(&(CatenaFinitaCfg){.src = plugin->id, .cap = NAME_MAX_LEN}));
    mmgr_line_put(&event, ",\"method\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &event,
               .text_bytes = (const unsigned char *)args->method,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->method, .cap = POOL_BYTES}));
    mmgr_line_put(&event, ",\"params\":");
    mmgr_line_put_n(&event, args->params, args->size);
    mmgr_line_put(&event, ",\"request\":");
    mmgr_line_put(&event, later ? request : "null");
    mmgr_line_put(&event, "}");
    if ((plugin->sink.emit != NULL) && mmgr_line_ok(&event))
    {
        EMBED_CALL(plugin->sink.emit, EachEventJsonSizeCfg, .context = plugin->sink.context, .event = "plugin-server",
                   .json = text, .size = event.at);
    }
    g_platform_guard->buf_release(text, g_servers_owner);
}

// What one start of a plugin's server holds: the start's own arguments, the place that it takes, whether its
// server started, and the server
typedef struct
{
    const ServersRootSinkCfg *start;
    unsigned int at;
    int started;
    Lsp *lsp;
} PluginsStarting;

// the languages of the plugin's `server` read into its place: each name, and its name in the protocol from `ids`
static void plugins_languages_read(const Json *json, unsigned int server, CliPluginServer *plugin)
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
                                            .node = item, .length_pointer = NULL);
        const char *const named =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = (name != NULL) ? EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = ids, .name = name)
                                              : JSON_NONE,
                       .length_pointer = NULL);
        if (name != NULL)
        {
            (void)cellul.copy(
                &(CatenaFinitaCfg){.dst = plugin->language[plugin->languages], .src = name, .cap = NAME_MAX_LEN});
            (void)cellul.copy(&(CatenaFinitaCfg){
                .dst = plugin->named[plugin->languages], .src = (named != NULL) ? named : name, .cap = NAME_MAX_LEN});
            plugin->languages += 1u;
        }
        item = json->node[item].next;
    }
}

// The methods of the array `methods` of the server `server` in `json` into `names`, LSP_METHODS at most, and their
// count into `count`. A server with no array takes no method. 1, or 0 with why given where the member is no array of
// strings or it has more than LSP_METHODS
static int plugins_methods_read(const Json *json, unsigned int server, const char **names, unsigned int *count,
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
                                            .node = item, .length_pointer = NULL);
        if (name == NULL)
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

// The plugin's server started from its kept plugin.json, as plugins_settings_of passes the plugin. Its toolchain
// finds its program. Its first words come before the words of its `args`. The options take `{folder}` as
// the program's folder
static void plugins_started(const EachPluginCfg *args)
{
    PluginsStarting *const starting = (PluginsStarting *)args->context;
    const ServersRootSinkCfg *const start = starting->start;
    const Json *const json = args->plugin->json;
    const unsigned int server = EMBED_CALL(plugins_setting_table.setting, PluginsSettingCfg, .json = json,
                                           .node = args->plugin->root, .key = "server");
    char program[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    if (server == JSON_NONE)
    {
        mmgr_line_put(start->err_msg, command_line_message("servers-plugins.plugin-s-plugin-json"));
        return;
    }
    if (!EMBED_CALL(servers_err_msg_json_internal.plugin_program, ServersErrMsgJsonCtx, .err_msg = start->err_msg,
                    .json = json, .server_u32 = server, .program = program, .folder_out = folder))
    {
        return;
    }
    Words *const words = (Words *)g_platform_guard->temporary_buf_alloc(sizeof(Words), g_servers_owner);
    const unsigned long long capacity = (start->length * 2ULL) + PATH_MAX_LEN + 16ULL;
    char *const options = g_platform_guard->temporary_buf_alloc(capacity, g_servers_owner);
    if ((words == NULL) || (options == NULL))
    {
        mmgr_line_put(start->err_msg, command_line_message("servers-plugins.no-room-start-plugin"));
        g_platform_guard->buf_release(words, g_servers_owner);
        g_platform_guard->buf_release(options, g_servers_owner);
        return;
    }
    words->count = 0u;
    words->used = 0u;
    words->full = 0;
    for (unsigned int at = 0u; at < start->firsts; at += 1u)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
                   .word_text = start->first_characters[at]);
    }
    EMBED_CALL(servers_json_server_internal.plugin_args, ServersJsonServerCtx, .json = json, .server_u32 = server,
               .folder = folder, .words = words);
    VerbaLinea optioned = mmgr_line_over(options, capacity);
    EMBED_CALL(servers_text_internal.plugin_folder_append, ServersTextCtx, .written = &optioned,
               .text = (start->options != NULL) ? start->options : "null",
               .length = (start->options != NULL) ? start->length : 4ULL, .folder = folder, .escaped = 1);
    // the place is the start's own until the job that puts the server there, as no reader reads a place with no
    // server
    CliPluginServer *const plugin = &s_plugin[starting->at];
    plugins_languages_read(json, server, plugin);
    plugin->sink = (start->sink != NULL) ? *start->sink : (ServersSink){0};
    const char *methods[LSP_METHODS];
    unsigned int method_count = 0u;
    const int methods_read = plugins_methods_read(json, server, methods, &method_count, start->err_msg);
    Lsp *const lsp =
        (methods_read && !words->full && mmgr_line_ok(&optioned))
            ? EMBED_CALL(lsp_err_msg.start, LspErrMsgCfg, .err_msg = start->err_msg, .program = program,
                         .request = words->word_text, .count = words->count, .root = start->root, .options = options,
                         .length = optioned.at, .recv = plugins_recv, .context = plugin, .overseen = start->id,
                         .overseen_role = CLI_OVERSEER_SERVER, .methods = methods, .method_count = method_count)
            : NULL;
    starting->lsp = lsp;
    starting->started = (lsp != NULL);
    g_platform_guard->buf_release(words, g_servers_owner);
    g_platform_guard->buf_release(options, g_servers_owner);
}

// the place of the plugin's server reserved, as a job of the plugins ring. That is its own place where one runs or
// starts, else a free place marked in use with the plugin's id and no server. CLI_SERVERS_PLUGINS where every place is
// in use
static void plugins_reserved_job(void *context)
{
    // Explicit cast reads the context as the look at the place
    PluginsLook *const look = (PluginsLook *)context;
    look->at = EMBED_CALL(plugins_position, ServersPluginsCtx, .id = look->id);
    if (look->at < CLI_SERVERS_PLUGINS)
    {
        look->lsp = s_plugin[look->at].lsp;
        return;
    }
    unsigned int at = 0u;
    while ((at < CLI_SERVERS_PLUGINS) && s_plugin[at].used)
    {
        at += 1u;
    }
    if (at < CLI_SERVERS_PLUGINS)
    {
        s_plugin[at].used = 1;
        s_plugin[at].lsp = NULL;
        s_plugin[at].languages = 0u;
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_plugin[at].id, .src = look->id, .cap = NAME_MAX_LEN});
    }
    look->at = (at < CLI_SERVERS_PLUGINS) ? at : CLI_SERVERS_PLUGINS;
    look->lsp = NULL;
}

// the server that a start made put in its place, or the place made free where none started, as a job of the plugins
// ring
static void plugins_placed_job(void *context)
{
    // Explicit cast reads the context as the start
    PluginsStarting *const starting = (PluginsStarting *)context;
    s_plugin[starting->at].lsp = starting->lsp;
    s_plugin[starting->at].used = (starting->lsp != NULL);
}

// The hand-over of the open files to a plugin's server that just started. It holds the start, and the files kept by
// their paths with their texts
typedef struct
{
    const PluginsStarting *starting;
    Keyed opened;
} PluginsHanding;

// One look at the place of a server that just started: the place, its server and a file's language. Then the
// protocol's name of the language copied out, empty where the server does not serve it
typedef struct
{
    unsigned int at;
    const Lsp *lsp;
    const char *language;
    char name[NAME_MAX_LEN];
} PluginsNamed;

// a file that the editor has open, kept by its path with its text. The call runs in a job of the stores ring
static void plugins_open_kept(const EachKeyedEntryCfg *args)
{
    // Explicit cast reads the context as the files kept
    Keyed *const opened = (Keyed *)args->context;
    // the store holds the path beside the key, after the key's end. A path past the bound of a path is not a file
    // that the editor can open, and the hand-over leaves it out
    char path[PATH_MAX_LEN];
    if (args->entry.adjacent_size >= sizeof(path))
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

// each file that the editor has open kept, as a job of the stores ring
static void plugins_open_kept_job(void *context)
{
    EMBED_CALL(keyed_each_table.each, KeyedEachCfg, .keyed = &s_servers_texts, .each = plugins_open_kept,
               .context = context);
}

// the protocol's name of a language for the server in the place, copied out, as a job of the plugins ring
static void plugins_named_job(void *context)
{
    // Explicit cast reads the context as the look
    PluginsNamed *const named = (PluginsNamed *)context;
    const char *const name = (s_plugin[named->at].lsp == named->lsp)
                                 ? EMBED_CALL(plugins_by_name, ServersPluginsCtx, .plugin = &s_plugin[named->at],
                                              .language = named->language)
                                 : NULL;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = named->name, .src = (name != NULL) ? name : "", .cap = NAME_MAX_LEN});
}

// a file kept, opened in the server that just started where the server serves its language and does not have it open
static void plugins_open_handed(const EachKeyedEntryCfg *args)
{
    // Explicit cast reads the context as the hand-over
    const PluginsHanding *const handing = (const PluginsHanding *)args->context;
    Lsp *const lsp = handing->starting->lsp;
    // the files kept hold only the paths within the bound of a path
    char path[PATH_MAX_LEN];
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->entry.cell, .offset = 0u, .dst = path, .bytes = (embed_word)args->entry.key_size});
    path[args->entry.key_size] = '\0';
    char language[NAME_MAX_LEN];
    if (!EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = language))
    {
        return;
    }
    PluginsNamed named = {handing->starting->at, lsp, language, {0}};
    cli_plugins_run(plugins_named_job, &named);
    if ((named.name[0] == '\0') || EMBED_CALL(lsp_path_out.has, LspPathOutCfg, .lsp = lsp, .path = path))
    {
        return;
    }
    char ignored[256];
    VerbaLinea quiet = {ignored, sizeof(ignored), 0ULL};
    (void)EMBED_CALL(lsp_err_msg_text.open, LspErrMsgTextCfg, .lsp = lsp, .path = path, .language_id = named.name,
                     .cell = args->entry.cell, .at = args->entry.text_at, .length = args->entry.text_size,
                     .err_msg = &quiet);
}

// The files that the editor has open, handed to the server that the start started. A job of the stores ring copies
// them, and the sends come after the job. The server's reader puts what the server sends through that ring, and a
// send in the job can wait on the reader
static void plugins_handed(const PluginsStarting *starting)
{
    PluginsHanding handing;
    memor.set(&(MemoriaCfg){.dst = &handing, .val = 0, .bytes = sizeof(handing)});
    handing.starting = starting;
    EMBED_CALL(keyed_name.begin, KeyedNameCfg, .keyed_out = &handing.opened, .name = "files to hand a plugin's server",
               .entries_max = s_servers_texts.entries_max);
    servers_stores_run(plugins_open_kept_job, &handing.opened);
    EMBED_CALL(keyed_each_table.each, KeyedEachCfg, .keyed = &handing.opened, .each = plugins_open_handed,
               .context = &handing);
    EMBED_CALL(keyed_name.clear, KeyedNameCfg, .keyed_out = &handing.opened);
}

int servers_plugin_start(const ServersRootSinkCfg *args)
{
    // a place found in use is the plugin's own, whose server runs or starts
    PluginsLook look = {args->id, CLI_SERVERS_PLUGINS, NULL};
    cli_plugins_run(plugins_reserved_job, &look);
    if ((look.at < CLI_SERVERS_PLUGINS) && (look.lsp != NULL))
    {
        return 1;
    }
    if (look.at == CLI_SERVERS_PLUGINS)
    {
        mmgr_line_put(args->err_msg, command_line_message("servers-plugins.servers-too-many-plugins"));
        return 0;
    }
    PluginsStarting starting = {args, look.at, 0, NULL};
    (void)EMBED_CALL(plugins_settings_of_table.of, PluginsSettingsOfCfg, .id = args->id, .each = plugins_started,
                     .context = &starting);
    // the hand-over holds the server of its own, because a stop can take the place's hold once the server is there
    if (starting.started)
    {
        EMBED_CALL(lsp_context.ref, LspContextCfg, .lsp = starting.lsp);
    }
    cli_plugins_run(plugins_placed_job, &starting);
    if (starting.started)
    {
        plugins_handed(&starting);
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = starting.lsp);
    }
    return starting.started;
}

int servers_plugin_answer(const ServersErrMsgIdCfg *args)
{
    Lsp *const lsp = EMBED_CALL(servers_err_msg_server_internal.plugin_get, ServersErrMsgServerCtx, .id = args->id,
                                .err_msg = args->err_msg);
    const int done =
        (lsp != NULL) && EMBED_CALL(lsp_answered_table.answered, LspAnsweredCfg, .lsp = lsp, .id = args->request,
                                    .result = args->result_text, .size = args->length, .err_msg = args->err_msg);
    if (lsp != NULL)
    {
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = lsp);
    }
    return done;
}

// the place of the plugin's server made free where the server runs, and the server taken, as a job of the plugins
// ring
static void plugins_taken_job(void *context)
{
    // Explicit cast reads the context as the look at the place
    PluginsLook *const look = (PluginsLook *)context;
    look->at = EMBED_CALL(plugins_position, ServersPluginsCtx, .id = look->id);
    look->lsp = (look->at < CLI_SERVERS_PLUGINS) ? s_plugin[look->at].lsp : NULL;
    if (look->lsp != NULL)
    {
        s_plugin[look->at].used = 0;
        s_plugin[look->at].lsp = NULL;
    }
}

// the server of the plugin that runs, referenced, as a job of the plugins ring: NULL where none runs
static void plugins_referenced_job(void *context)
{
    // Explicit cast reads the context as the look at the place
    PluginsLook *const look = (PluginsLook *)context;
    look->at = EMBED_CALL(plugins_position, ServersPluginsCtx, .id = look->id);
    look->lsp = (look->at < CLI_SERVERS_PLUGINS) ? s_plugin[look->at].lsp : NULL;
    if (look->lsp != NULL)
    {
        EMBED_CALL(lsp_context.ref, LspContextCfg, .lsp = look->lsp);
    }
}

void servers_plugin_stop(const ServersRootSinkCfg *args)
{
    // the place made free in a job where its server runs, and the server stopped after the job. A place whose start
    // goes on stays the start's
    PluginsLook look = {args->id, CLI_SERVERS_PLUGINS, NULL};
    cli_plugins_run(plugins_taken_job, &look);
    Lsp *const lsp = look.lsp;
    if (lsp != NULL)
    {
        EMBED_CALL(lsp_context.stop, LspContextCfg, .lsp = lsp);
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = lsp);
    }
}

// the server of plugin `id`, referenced, or NULL with why given where none runs
static Lsp *servers_plugin_get(const ServersErrMsgServerCtx *args)
{
    PluginsLook look = {args->id, CLI_SERVERS_PLUGINS, NULL};
    cli_plugins_run(plugins_referenced_job, &look);
    Lsp *const lsp = look.lsp;
    if (lsp == NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "servers-plugins.no-server-plugin-runs",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){args->id},
                                               .count = 1u});
    }
    return lsp;
}

int servers_plugin_request(const ServersErrMsgCfg *args)
{
    const char *method = args->method;
    const char *params = args->params;
    unsigned long long length = args->length;
    unsigned long long wait = args->wait;
    VerbaLinea *err_msg = args->err_msg;
    Lsp *const lsp = EMBED_CALL(servers_err_msg_server_internal.plugin_get, ServersErrMsgServerCtx, .id = args->id,
                                .err_msg = err_msg);
    LspAnswer answer = {NULL, NULL, 0ULL};
    const int done = (lsp != NULL) && EMBED_CALL(lsp_err_msg_length.request, LspErrMsgLengthCfg, .lsp = lsp,
                                                 .method = method, .params = params, .length = length, .wait = wait,
                                                 .answer = &answer, .err_msg = err_msg);
    if (lsp != NULL)
    {
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = lsp);
    }
    if (done)
    {
        (void)mmgr_line_put_n(args->result, answer.text, answer.size);
    }
    g_platform_guard->buf_release(answer.message, g_servers_owner);
    return done;
}

int servers_plugin_notify(const ServersErrMsgCfg *args)
{
    const char *method = args->method;
    const char *params = args->params;
    unsigned long long length = args->length;
    VerbaLinea *err_msg = args->err_msg;
    Lsp *const lsp = EMBED_CALL(servers_err_msg_server_internal.plugin_get, ServersErrMsgServerCtx, .id = args->id,
                                .err_msg = err_msg);
    const int done =
        (lsp != NULL) && EMBED_CALL(lsp_err_msg_length.notify, LspErrMsgLengthCfg, .lsp = lsp, .method = method,
                                    .params = params, .length = length, .err_msg = err_msg);
    if (lsp != NULL)
    {
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = lsp);
    }
    return done;
}

// The servers that a change goes to: the change, and each server referenced with the name of the file's language for
// it. The name is NULL where the server does not serve it. Each name is a copy in `names`, which a stop of its server
// does not change. Last, their count
typedef struct
{
    const CliPluginsChange *change;
    Lsp *owners[CLI_SERVERS_PLUGINS];
    const char *named[CLI_SERVERS_PLUGINS];
    char names[CLI_SERVERS_PLUGINS][NAME_MAX_LEN];
    unsigned int count;
} PluginsGathered;

// each running server that serves the changed file's language or has the file open, referenced, as a job of the
// plugins ring
static void plugins_gathered_job(void *context)
{
    // Explicit cast reads the context as the servers gathered
    PluginsGathered *const gathered = (PluginsGathered *)context;
    for (unsigned int at = 0u; at < CLI_SERVERS_PLUGINS; at += 1u)
    {
        const char *const name =
            (s_plugin[at].used && (s_plugin[at].lsp != NULL) && (gathered->change->language != NULL))
                ? EMBED_CALL(plugins_by_name, ServersPluginsCtx, .plugin = &s_plugin[at],
                             .language = gathered->change->language)
                : NULL;
        if (s_plugin[at].used && (s_plugin[at].lsp != NULL) &&
            ((name != NULL) ||
             EMBED_CALL(lsp_path_out.has, LspPathOutCfg, .lsp = s_plugin[at].lsp, .path = gathered->change->path)))
        {
            EMBED_CALL(lsp_context.ref, LspContextCfg, .lsp = s_plugin[at].lsp);
            gathered->owners[gathered->count] = s_plugin[at].lsp;
            // the name copied out of the place, which a later start can take
            (void)cellul.copy(&(CatenaFinitaCfg){
                .dst = gathered->names[gathered->count], .src = (name != NULL) ? name : "", .cap = NAME_MAX_LEN});
            gathered->named[gathered->count] = (name != NULL) ? gathered->names[gathered->count] : NULL;
            gathered->count += 1u;
        }
    }
}

// what the editor did to a file, sent to each plugin server that serves it or has it open. The call returns how many
// servers got it
static unsigned int plugins_change_send(const ServersPluginsCtx *args)
{
    // the servers that serve the file or have it open gathered and referenced in a job, and each sent the change
    // after it
    PluginsGathered gathered = {args->change, {NULL}, {NULL}, {{0}}, 0u};
    cli_plugins_run(plugins_gathered_job, &gathered);
    Lsp *const *const owners = gathered.owners;
    const char *const *const named = gathered.named;
    const unsigned int count = gathered.count;
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const int has = EMBED_CALL(lsp_path_out.has, LspPathOutCfg, .lsp = owners[at], .path = args->change->path);
        if (args->change->closes && has)
        {
            (void)EMBED_CALL(lsp_err_msg_text.close, LspErrMsgTextCfg, .lsp = owners[at], .path = args->change->path,
                             .err_msg = &err_msg);
        }
        else if (!args->change->closes && has)
        {
            (void)EMBED_CALL(lsp_err_msg_text.change, LspErrMsgTextCfg, .lsp = owners[at], .path = args->change->path,
                             .text = args->change->text, .length = args->change->size, .err_msg = &err_msg);
        }
        else if (!args->change->closes && (named[at] != NULL))
        {
            (void)EMBED_CALL(lsp_err_msg_text.open, LspErrMsgTextCfg, .lsp = owners[at], .path = args->change->path,
                             .language_id = named[at], .text = args->change->text, .length = args->change->size,
                             .err_msg = &err_msg);
        }
        EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = owners[at]);
    }
    return count;
}

static int servers_plugins_open(const ServersPathSizeLanguageCtx *args)
{
    const CliPluginsChange change = {args->path, args->language, args->text, args->size, 0};
    return EMBED_CALL(plugins_change_send, ServersPluginsCtx, .change = &change) > 0u;
}

static void servers_plugins_change(const ServersPathSizeLanguageCtx *args)
{
    const CliPluginsChange change = {args->path, NULL, args->text, args->size, 0};
    (void)EMBED_CALL(plugins_change_send, ServersPluginsCtx, .change = &change);
}

void servers_plugins_close(const ServersPathLspCtx *args)
{
    const CliPluginsChange change = {args->path, NULL, "", 0ULL, 1};
    (void)EMBED_CALL(plugins_change_send, ServersPluginsCtx, .change = &change);
}

// A look for the next plugin server that has a file open: the look's arguments, and the server found
typedef struct
{
    const ServersPathIdCtx *args;
    Lsp *found;
} PluginsOwner;

// the next plugin server from `at` that has the file open, referenced, its id written, as a job of the plugins
// ring
static void plugins_owner_job(void *context)
{
    // Explicit cast reads the context as the look for an owner
    PluginsOwner *const owner = (PluginsOwner *)context;
    const ServersPathIdCtx *const args = owner->args;
    unsigned int *at = args->at_pointer;
    const char *path = args->path;
    Lsp *found = NULL;
    while ((found == NULL) && (*at < CLI_SERVERS_PLUGINS))
    {
        const CliPluginServer *const plugin = &s_plugin[*at];
        *at += 1u;
        if (plugin->used && (plugin->lsp != NULL) &&
            EMBED_CALL(lsp_path_out.has, LspPathOutCfg, .lsp = plugin->lsp, .path = path))
        {
            EMBED_CALL(lsp_context.ref, LspContextCfg, .lsp = plugin->lsp);
            found = plugin->lsp;
            memor.cpy(&(MemoriaCfg){.dst = args->id_out, .src = plugin->id, .bytes = NAME_MAX_LEN});
        }
    }
    owner->found = found;
}

static Lsp *servers_plugin_owner_get(const ServersPathIdCtx *args)
{
    PluginsOwner owner = {args, NULL};
    cli_plugins_run(plugins_owner_job, &owner);
    return owner.found;
}
