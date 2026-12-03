// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// scripts.c: the hosts of the script plugins (scripts.h). A host is a language server to the LSP client. Its process is
// Node, with the program host.js, written into orior's own folder and read from there. Node starts with its permission
// model, and host.js is the only file that it reads. The plugin's code, its id and the state that it keeps go to the
// host in `initialize`.
//
// The host reports to the overseer as a plugin, under the plugin's id, within its resources. A watcher thread stops
// each host after a quiet, and the state that the plugin keeps goes into plugin_state/<id>.json first
#include "../command_line/pool.h"
#include "../machine/overseer.h"
#include "../messages/messages.h"
#include "../plugins/plugins.h"
#include "../programs/executables.h"
#include "../servers/lsp.h"
#include "../text/json_tree.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "scripts_internal.h"

// the most bytes of a plugin's code, the most bytes of its stored state, and how often the watcher looks, in
// milliseconds
#define CLI_SCRIPTS_CODE_MAX (4ULL << 20u)
#define CLI_SCRIPTS_STATE_MAX (1ULL << 20u)
#define CLI_SCRIPTS_LOOK_MS 1000u

// The first release of each line of Node that holds the fix of every escape of its permission model that the line's
// security releases name. A line newer than CLI_SCRIPTS_NODE_NEWEST is newer than those fixes. Any other line is past
// its support, or it has no permission model, and the host refuses it
typedef struct
{
    unsigned long long major;
    unsigned long long minor;
    unsigned long long patch;
} ScriptsNodeRelease;
static const ScriptsNodeRelease s_scripts_node_fixed[] = {
    {22ULL, 23ULL, 4ULL},
    {24ULL, 22ULL, 1ULL},
    {26ULL, 12ULL, 1ULL},
};
#define CLI_SCRIPTS_NODE_LINES (sizeof(s_scripts_node_fixed) / sizeof(s_scripts_node_fixed[0]))
#define CLI_SCRIPTS_NODE_NEWEST 26ULL

// the variables of the environment that the host runs without: each one adds to Node's flags or to where it loads from
static const PlatformSetting s_scripts_host_unset[] = {{"NODE_OPTIONS", NULL}, {"NODE_PATH", NULL}};
#define CLI_SCRIPTS_HOST_UNSET (sizeof(s_scripts_host_unset) / sizeof(s_scripts_host_unset[0]))

// the methods that the host sends and scripts_recv takes: a call of the plugin's, and a line that the plugin logs
static const char *const s_scripts_host_methods[] = {"orior/call", "window/logMessage"};
#define CLI_SCRIPTS_HOST_METHODS (sizeof(s_scripts_host_methods) / sizeof(s_scripts_host_methods[0]))

// The states of a host's place. An ask that writes its plugin's id holds the place in `SCRIPTS_HOST_NAMING`. A named
// place whose host starts is in `SCRIPTS_HOST_STARTING`. A place that the call took out, whose passes drain, is in
// `SCRIPTS_HOST_STOPPING`
#define SCRIPTS_HOST_FREE 0u
#define SCRIPTS_HOST_NAMING 1u
#define SCRIPTS_HOST_STARTING 2u
#define SCRIPTS_HOST_RUNNING 3u
#define SCRIPTS_HOST_STOPPING 4u

// One host: the state of its place, its plugin's id, the server it runs as, the asks under way, and when the last ask
// ended. The ask that names a place writes its id, and the start writes its server, each before the store of the
// next state
typedef struct
{
    embed_atomic_u32 state;
    char id[CLI_NAME_MAX_LEN];
    CliLsp *lsp;
    embed_atomic_u32 asks;
    embed_atomic_word quiet_from;
} ScriptsHost;

// The resources of a plugin: its working set in bytes, its share of one processor in percent, and the milliseconds of
// one ask
typedef struct
{
    unsigned long long memory_bytes;
    unsigned int cpu_percent;
    unsigned long long ask_ms;
} ScriptsResources;

// The hosts, the turnstiles that each read of a place passes through, and the wake that each move of a state wakes.
// Last is the watcher, and 1 once a start claimed it with one compare-and-swap
static ScriptsHost s_hosts[CLI_SCRIPTS_HOSTS];
static EmbedTurnstiles s_hosts_turnstiles;
static CliWake s_hosts_wake = CLI_WAKE_INIT;
static CliThread s_watcher;
static embed_atomic_u32 s_watching;

typedef struct
{
    const char *id;
    const char *leaf;
    const char *name;
    char *path_out;
    VerbaLinea *err_msg;
    ScriptsResources *resources;
    const CliJson *json;
    unsigned int node;
    const char *key;
    unsigned long long fallback;
    unsigned int at;
    CliLsp *lsp;
    VerbaLinea *out;
} ScriptsCtx;

// The place below `below` of the host of the plugin `id`, in `SCRIPTS_HOST_STARTING` or `SCRIPTS_HOST_RUNNING`, with
// its state into `state_out`. CLI_SCRIPTS_HOSTS where none is. 1 into `naming_out` where a place below `below` is in
// `SCRIPTS_HOST_NAMING`, whose id the call cannot read yet. The caller is in a pass
static unsigned int hosts_named(const char *id, unsigned int below, embed_u32 *state_out, int *naming_out)
{
    *naming_out = 0;
    for (unsigned int at = 0u; at < below; at += 1u)
    {
        const embed_u32 state = EMBED_ATOMIC_LOAD(&s_hosts[at].state);
        *naming_out = *naming_out || (state == SCRIPTS_HOST_NAMING);
        if (((state == SCRIPTS_HOST_STARTING) || (state == SCRIPTS_HOST_RUNNING)) &&
            cellul.eq(&(CatenaFinitaCfg){.src = s_hosts[at].id, .other = id, .cap = CLI_NAME_MAX_LEN}))
        {
            *state_out = state;
            return at;
        }
    }
    return CLI_SCRIPTS_HOSTS;
}

// the pass of this thread through the hosts' turnstiles begun, at the address of a local of its caller
static unsigned int hosts_entered(const void *address)
{
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    return EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_hosts_turnstiles,
                      (embed_atomic_uptr_value)(embed_word)address);
}

// The place `at` that the caller took out into `SCRIPTS_HOST_STOPPING`, given back free once the passes that may read
// it drained.
// Each wait on a state wakes
static void hosts_freed(unsigned int at)
{
    EMBED_ATOMIC_STORE(&s_hosts[at].state, SCRIPTS_HOST_STOPPING);
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_hosts_turnstiles);
    s_hosts[at].lsp = NULL;
    EMBED_ATOMIC_STORE(&s_hosts[at].state, SCRIPTS_HOST_FREE);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_hosts_wake);
}

// the path of a file in a folder of orior's own folder (scripts_internal.h)
int cli_scripts_path(const CliScriptsPathCtx *args)
{
    char home[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = home))
    {
        mmgr_line_put(args->err_msg, cli_message("requests-history.cannot-find-orior-folder"));
        return 0;
    }
    VerbaLinea folder = {args->path_out, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&folder, home);
    mmgr_line_put(&folder, "/");
    mmgr_line_put(&folder, args->leaf);
    if ((mmgr_line_finish(&folder) == 0ULL) ||
        !EMBED_CALL(cli_words_err_msg_internal.private_folder_init, CliWordsErrMsgCtx, .folder = args->path_out))
    {
        cli_message_put(&(CliMessageCfg){.id = "scripts.cannot-make-folder-orior",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"leaf"},
                                         .values = (const char *const[]){args->leaf},
                                         .count = 1u});
        return 0;
    }
    mmgr_line_put(&folder, "/");
    mmgr_line_put(&folder, args->name);
    return mmgr_line_finish(&folder) != 0ULL;
}

// the whole number that the dotted `key` reaches in a plugin's settings, `fallback` where it reaches none or no number
EMBED_INLINE unsigned long long scripts_number(const ScriptsCtx *args)
{
    const unsigned int node = EMBED_CALL(cli_plugins_setting_table.setting, CliPluginsSettingCfg, .json = args->json,
                                         .node = args->node, .key = args->key);
    if ((node == CLI_JSON_NONE) || (args->json->node[node].type != CFG_JSON_NUMBER))
    {
        return args->fallback;
    }
    const char *const text = args->json->text + args->json->node[node].text;
    unsigned long long value = 0ULL;
    unsigned long long at = 0ULL;
    // Explicit cast reads the byte as its code point
    while ((at < args->json->node[node].length) &&
           ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]}))
    {
        value = (value * 10ULL) + (unsigned long long)(text[at] - '0');
        at += 1ULL;
    }
    return ((at == 0ULL) || (value == 0ULL)) ? args->fallback : value;
}

// the resources of one plugin read from its kept settings, as cli_plugins_settings_of passes it
static void scripts_resources_read(const CliEachPluginCfg *args)
{
    ScriptsResources *const resources = (ScriptsResources *)args->context;
    const CliJson *const json = args->plugin->json;
    const unsigned int root = args->plugin->root;
    resources->memory_bytes = EMBED_CALL(scripts_number, ScriptsCtx, .json = json, .node = root,
                                         .key = "resources.memoryMiB", .fallback = CLI_SCRIPTS_MEMORY_MIB) *
                              (1ULL << 20u);
    // a share of one processor past what an unsigned int counts names no processor share a machine has
    resources->cpu_percent =
        (unsigned int)EMBED_CALL(scripts_number, ScriptsCtx, .json = json, .node = root, .key = "resources.cpuPercent",
                                 .fallback = CLI_SCRIPTS_CPU_PERCENT);
    resources->ask_ms = EMBED_CALL(scripts_number, ScriptsCtx, .json = json, .node = root,
                                   .key = "resources.askSeconds", .fallback = CLI_SCRIPTS_ASK_SECONDS) *
                        1000ULL;
}

// what the host sends unprompted. A call of `orior.*` goes to the calls of scripts_calls.c, with the host's plugin and
// server. A line that the plugin logs goes nowhere
static void scripts_recv(const CliLspRecvCfg *args)
{
    const ScriptsHost *const host = (const ScriptsHost *)args->context;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->method, .other = "orior/call", .cap = 16u}))
    {
        EMBED_CALL(cli_scripts_internal.call, CliScriptsCallCtx, .id = host->id, .lsp = host->lsp,
                   .params = args->params, .size = args->size, .answer = args->answer);
    }
}

// the host of the overseer's record ended at once, past one of its plugin's limits
static void scripts_overseen_end(void *context)
{
    ScriptsHost *const host = (ScriptsHost *)context;
    const unsigned int place = hosts_entered(&host);
    CliLsp *const lsp = (EMBED_ATOMIC_LOAD(&host->state) == SCRIPTS_HOST_RUNNING) ? host->lsp : NULL;
    if (lsp != NULL)
    {
        EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = lsp);
    }
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_hosts_turnstiles, place);
    if (lsp != NULL)
    {
        cli_scripts_processes_end(lsp);
        EMBED_CALL(cli_lsp_context.kill, CliLspContextCfg, .lsp = lsp);
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = lsp);
    }
}

// the options of `initialize` for the plugin `id` into `out`: its id, its code and the state it stored, as JSON. 1, or
// 0 with why given
EMBED_INLINE int scripts_options(const ScriptsCtx *args)
{
    VerbaLinea *const out = args->out;
    char *const code_text = g_platform_guard->temporary_buf_alloc(CLI_SCRIPTS_CODE_MAX, g_cli_scripts_owner);
    if (code_text == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("scripts.no-room-plugin-s"));
        return 0;
    }
    VerbaLinea code = mmgr_line_over(code_text, CLI_SCRIPTS_CODE_MAX);
    const int read =
        EMBED_CALL(cli_plugins_id.code_get, CliPluginsIdCfg, .id = args->id, .err_msg = args->err_msg, .out = &code);
    char state_path[CLI_PATH_MAX_LEN];
    char state_name[CLI_NAME_MAX_LEN + 8u];
    VerbaLinea named = {state_name, sizeof(state_name), 0ULL};
    mmgr_line_put(&named, args->id);
    mmgr_line_put(&named, ".json");
    unsigned long long state_size = 0ULL;
    const unsigned char *const state =
        (read && (mmgr_line_finish(&named) != 0ULL) &&
         EMBED_CALL(cli_scripts_internal.path, CliScriptsPathCtx, .leaf = "plugin_state", .name = state_name,
                    .path_out = state_path, .err_msg = args->err_msg))
            ? EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = state_path, .size_pointer = &state_size,
                         .owner = g_cli_scripts_owner)
            : NULL;
    if (read)
    {
        mmgr_line_put(out, "{\"id\":");
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = out,
                   .text_bytes = (const unsigned char *)args->id,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = CLI_NAME_MAX_LEN}));
        mmgr_line_put(out, ",\"code\":");
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = out,
                   .text_bytes = (const unsigned char *)code_text, .length = code.at);
        mmgr_line_put(out, ",\"state\":");
        mmgr_line_put_n(out, ((state != NULL) && (state_size > 0ULL)) ? (const char *)state : "null",
                        ((state != NULL) && (state_size > 0ULL)) ? state_size : 4ULL);
        mmgr_line_put(out, "}");
    }
    g_platform_guard->persistent_buf_release((void *)(embed_word)state, g_cli_scripts_owner);
    g_platform_guard->persistent_buf_release(code_text, g_cli_scripts_owner);
    if (read && !mmgr_line_ok(out))
    {
        mmgr_line_put(args->err_msg, cli_message("scripts.plugin-s-code-state"));
    }
    return read && mmgr_line_ok(out);
}

// The watcher: each host quiet for CLI_SCRIPTS_QUIET_MS stopped, once a CLI_SCRIPTS_LOOK_MS. No caller waits for the
// watcher, and a look works in cells of the pool. Thus each look holds a pass of the pool, and the watcher holds none
// while it pauses. Where the pool refuses the pass, the process ends, and the watcher ends with it
static void scripts_watch(void *context)
{
    (void)context;
    PlatformPoolPass pass;
    for (;;)
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = CLI_SCRIPTS_LOOK_MS);
        if (!platform_pool_pass_entered(&pass))
        {
            return;
        }
        EMBED_CALL(cli_scripts.quiet, CliScriptsCfg, .now_ms = cli_clock_milliseconds());
        platform_pool_pass_left(&pass);
    }
}

// The host of the plugin `id` started into the place `at`, which the caller named. 1 with the place running, or 0 with
// why given and the place given back
EMBED_INLINE int scripts_start(const ScriptsCtx *args)
{
    char host_path[CLI_PATH_MAX_LEN];
    char node[CLI_PATH_MAX_LEN];
    int ready = EMBED_CALL(cli_scripts_internal.path, CliScriptsPathCtx, .leaf = "plugin_host", .name = "host.js",
                           .path_out = host_path, .err_msg = args->err_msg) &&
                EMBED_CALL(cli_executables_tool.program, CliExecutablesToolCfg, .tool = "node", .name = "node",
                           .path = node, .err_msg = args->err_msg);
    // the host runs under Node's permission model, on a release that holds the fix of every escape known for its line
    unsigned long long major = 0ULL;
    unsigned long long minor = 0ULL;
    unsigned long long patch = 0ULL;
    ready = ready && EMBED_CALL(cli_executables_version.read, CliExecutablesVersionCfg, .program = node,
                                .major = &major, .minor = &minor, .patch = &patch, .err_msg = args->err_msg);
    const ScriptsNodeRelease *fixed = NULL;
    for (unsigned int line = 0u; line < CLI_SCRIPTS_NODE_LINES; line += 1u)
    {
        fixed = (s_scripts_node_fixed[line].major == major) ? &s_scripts_node_fixed[line] : fixed;
    }
    const int newer = major > CLI_SCRIPTS_NODE_NEWEST;
    const int patched =
        (fixed != NULL) && ((minor > fixed->minor) || ((minor == fixed->minor) && (patch >= fixed->patch)));
    if (ready && !newer && !patched)
    {
        cli_message_put(&(CliMessageCfg){.id = "scripts.node-refused-permission-model",
                                         .out = args->err_msg,
                                         .number_names = (const char *const[]){"major", "minor", "patch"},
                                         .numbers = (const unsigned long long[]){(unsigned long long)(major),
                                                                                 (unsigned long long)(minor),
                                                                                 (unsigned long long)(patch)},
                                         .number_count = 3u});
        ready = 0;
    }
    // the host's folder is its root and where it starts: host.js's path up to its last separator
    char host_folder[CLI_PATH_MAX_LEN];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = host_folder, .src = host_path, .cap = CLI_PATH_MAX_LEN});
    const unsigned long long name_at = cellul.len(&(CatenaFinitaCfg){.src = host_folder, .cap = CLI_PATH_MAX_LEN});
    host_folder[(ready && (name_at > 8ULL)) ? (name_at - 8ULL) : 0ULL] = '\0';
    if (ready && !EMBED_CALL(cli_path_bytes_internal.private_file_write, CliPathBytesCtx, .path = host_path,
                             .bytes = g_cli_scripts_host, .size = g_cli_scripts_host_size, .fresh = 1))
    {
        mmgr_line_put(args->err_msg, cli_message("scripts.cannot-write-host-into"));
        ready = 0;
    }
    ScriptsResources resources = {CLI_SCRIPTS_MEMORY_MIB << 20u, CLI_SCRIPTS_CPU_PERCENT,
                                  CLI_SCRIPTS_ASK_SECONDS * 1000ULL};
    (void)EMBED_CALL(cli_plugins_settings_of_table.of, CliPluginsSettingsOfCfg, .id = args->id,
                     .each = scripts_resources_read, .context = &resources);
    const unsigned long long options_capacity = (CLI_SCRIPTS_CODE_MAX * 6ULL) + CLI_SCRIPTS_STATE_MAX + 512ULL;
    char *const options_text =
        ready ? g_platform_guard->temporary_buf_alloc(options_capacity, g_cli_scripts_owner) : NULL;
    VerbaLinea options = mmgr_line_over(options_text, (options_text != NULL) ? options_capacity : 0ULL);
    ready = ready && (options_text != NULL) &&
            EMBED_CALL(scripts_options, ScriptsCtx, .id = args->id, .err_msg = args->err_msg, .out = &options);
    char allow[CLI_PATH_MAX_LEN + 32u];
    char heap[48];
    VerbaLinea allowed = {allow, sizeof(allow), 0ULL};
    mmgr_line_put(&allowed, "--allow-fs-read=");
    mmgr_line_put(&allowed, host_path);
    VerbaLinea heaped = {heap, sizeof(heap), 0ULL};
    mmgr_line_put(&heaped, "--max-old-space-size=");
    mmgr_line_decimal(&heaped, resources.memory_bytes >> 20u, 1u);
    ready = ready && (mmgr_line_finish(&allowed) != 0ULL) && (mmgr_line_finish(&heaped) != 0ULL);
    // The permission model grants the host a read of its own file alone. It grants no write and no network. It grants
    // no worker, child process, addon or WASI. node:sqlite reaches files past the model, and the host has none
    const char *const words[] = {
        "--permission", allow, "--no-experimental-sqlite", "--disallow-code-generation-from-strings", heap, host_path};
    CliLsp *const lsp =
        ready ? EMBED_CALL(cli_lsp_err_msg.start, CliLspErrMsgCfg, .err_msg = args->err_msg, .program = node,
                           .request = words, .count = 6u, .settings = s_scripts_host_unset,
                           .setting_count = CLI_SCRIPTS_HOST_UNSET, .root = host_folder, .options = options.out,
                           .length = options.at, .recv = scripts_recv, .context = &s_hosts[args->at],
                           .overseen = args->id, .overseen_role = CLI_OVERSEER_PLUGIN,
                           .methods = s_scripts_host_methods, .method_count = CLI_SCRIPTS_HOST_METHODS)
              : NULL;
    g_platform_guard->persistent_buf_release(options_text, g_cli_scripts_owner);
    if (lsp == NULL)
    {
        hosts_freed(args->at);
        return 0;
    }
    s_hosts[args->at].lsp = lsp;
    EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_hosts[args->at].quiet_from,
               .value = cli_clock_milliseconds());
    EMBED_ATOMIC_STORE(&s_hosts[args->at].state, SCRIPTS_HOST_RUNNING);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_hosts_wake);
    EMBED_CALL(cli_overseer.limits, CliOverseerCfg, .name = args->id, .memory_bytes = resources.memory_bytes,
               .cpu_percent = resources.cpu_percent, .ask_ms = resources.ask_ms, .end = scripts_overseen_end,
               .context = &s_hosts[args->at]);
    // one compare-and-swap claims the start of the watcher, and a start that the system refused gives the claim back
    embed_u32 none = 0u;
    if (EMBED_ATOMIC_CAS_32(&s_watching, &none, 1u))
    {
        s_watcher = (CliThread){scripts_watch, NULL, 0u};
        if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_watcher))
        {
            EMBED_ATOMIC_STORE(&s_watching, 0u);
        }
    }
    return 1;
}

// the state that the host's plugin keeps asked for and stored, then the host stopped. The caller took its place out of
// the table before, and the server is the caller's to give back
EMBED_INLINE void scripts_state_stop(const ScriptsCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliLspAnswer answer = {NULL, NULL, 0ULL};
    if (EMBED_CALL(cli_lsp_err_msg_length.request, CliLspErrMsgLengthCfg, .lsp = args->lsp, .method = "orior/saveState",
                   .params = "null", .length = 4ULL, .wait = CLI_SCRIPTS_ASK_SECONDS * 1000ULL, .answer = &answer,
                   .err_msg = &err_msg) &&
        (answer.size > 0ULL) && !cellul.eq(&(CatenaFinitaCfg){.src = answer.text, .other = "null", .cap = answer.size}))
    {
        char state_path[CLI_PATH_MAX_LEN];
        char state_name[CLI_NAME_MAX_LEN + 8u];
        VerbaLinea named = {state_name, sizeof(state_name), 0ULL};
        mmgr_line_put(&named, args->id);
        mmgr_line_put(&named, ".json");
        if ((mmgr_line_finish(&named) != 0ULL) &&
            EMBED_CALL(cli_scripts_internal.path, CliScriptsPathCtx, .leaf = "plugin_state", .name = state_name,
                       .path_out = state_path, .err_msg = &err_msg))
        {
            (void)EMBED_CALL(cli_path_bytes_internal.private_file_write, CliPathBytesCtx, .path = state_path,
                             .bytes = answer.text, .size = answer.size, .fresh = 1);
        }
    }
    g_platform_guard->persistent_buf_release(answer.message, g_cli_servers_owner);
    cli_scripts_processes_end(args->lsp);
    EMBED_CALL(cli_lsp_context.stop, CliLspContextCfg, .lsp = args->lsp);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = args->lsp);
}

// What one look at the hosts found for an ask. That is its host to use, or a state to wait out, or an ended host that
// the look took out. Else another look goes at once, or the ask starts a host where none is
#define SCRIPTS_ASK_USE 0u
#define SCRIPTS_ASK_WAIT 1u
#define SCRIPTS_ASK_ENDED 2u
#define SCRIPTS_ASK_AGAIN 3u
#define SCRIPTS_ASK_START 4u

// One look at the hosts for the plugin `id`, inside a pass. A running host that lives is kept for the ask, with its
// ask counted. A running host whose process ended goes to the look that takes it out with one compare-and-swap. The
// look's answer, with the place and the server into `at_out` and `lsp_out`
static unsigned int hosts_looked(const char *id, unsigned int *at_out, CliLsp **lsp_out)
{
    const unsigned int place = hosts_entered(&at_out);
    embed_u32 state = SCRIPTS_HOST_FREE;
    int naming = 0;
    const unsigned int at = hosts_named(id, CLI_SCRIPTS_HOSTS, &state, &naming);
    unsigned int answer = naming ? SCRIPTS_ASK_WAIT : SCRIPTS_ASK_START;
    if ((at < CLI_SCRIPTS_HOSTS) && (state == SCRIPTS_HOST_STARTING))
    {
        answer = SCRIPTS_ASK_WAIT;
    }
    else if (at < CLI_SCRIPTS_HOSTS)
    {
        CliLsp *const lsp = s_hosts[at].lsp;
        embed_u32 running = SCRIPTS_HOST_RUNNING;
        if (EMBED_CALL(cli_lsp_context.alive, CliLspContextCfg, .lsp = lsp))
        {
            EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = lsp);
            (void)EMBED_CALL(embed_atomic_u32_table.fetch_add, EmbedAtomicU32FetchAddCfg, .word = &s_hosts[at].asks,
                             .value = 1u);
            answer = SCRIPTS_ASK_USE;
        }
        else
        {
            answer = EMBED_ATOMIC_CAS_32(&s_hosts[at].state, &running, SCRIPTS_HOST_STOPPING) ? SCRIPTS_ASK_ENDED
                                                                                           : SCRIPTS_ASK_AGAIN;
        }
        *lsp_out = lsp;
    }
    *at_out = at;
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_hosts_turnstiles, place);
    return answer;
}

// A free place taken and named for the plugin `id`. One compare-and-swap from free takes it, the id goes in, and the
// store of `SCRIPTS_HOST_STARTING` names it. Then the place keeps the plugin only where no lower place names it. The
// call waits for each lower place in `SCRIPTS_HOST_NAMING`. The place, or CLI_SCRIPTS_HOSTS where none is free or a
// lower one keeps the plugin
static unsigned int hosts_claimed(const char *id)
{
    unsigned int at = 0u;
    for (;;)
    {
        if (at == CLI_SCRIPTS_HOSTS)
        {
            return at;
        }
        embed_u32 free_state = SCRIPTS_HOST_FREE;
        if (EMBED_ATOMIC_CAS_32(&s_hosts[at].state, &free_state, SCRIPTS_HOST_NAMING))
        {
            break;
        }
        at += 1u;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_hosts[at].id, .src = id, .cap = CLI_NAME_MAX_LEN});
    EMBED_ATOMIC_STORE(&s_hosts[at].asks, 0u);
    EMBED_ATOMIC_STORE(&s_hosts[at].state, SCRIPTS_HOST_STARTING);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_hosts_wake);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_hosts_wake);
        const unsigned int place = hosts_entered(&seen);
        embed_u32 state = SCRIPTS_HOST_FREE;
        int naming = 0;
        const unsigned int lower = hosts_named(id, at, &state, &naming);
        EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_hosts_turnstiles, place);
        if (lower < CLI_SCRIPTS_HOSTS)
        {
            hosts_freed(at);
            return CLI_SCRIPTS_HOSTS;
        }
        if (!naming)
        {
            return at;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_hosts_wake, .seen = seen);
    }
}

// 1 where no place is free, inside a pass
static int hosts_full(void)
{
    int full = 1;
    const unsigned int place = hosts_entered(&full);
    for (unsigned int at = 0u; full && (at < CLI_SCRIPTS_HOSTS); at += 1u)
    {
        full = EMBED_ATOMIC_LOAD(&s_hosts[at].state) != SCRIPTS_HOST_FREE;
    }
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_hosts_turnstiles, place);
    return full;
}

// The host of an ask found running, its server kept for the ask and its ask counted. A host whose process ended,
// past a limit or of itself, gives its place back, and the ask starts the plugin's host again. The place, or
// CLI_SCRIPTS_HOSTS with why given
static unsigned int hosts_asked(const CliScriptsCfg *args, CliLsp **lsp_out)
{
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_hosts_wake);
        unsigned int at = CLI_SCRIPTS_HOSTS;
        CliLsp *lsp = NULL;
        const unsigned int answer = hosts_looked(args->id, &at, &lsp);
        if (answer == SCRIPTS_ASK_USE)
        {
            *lsp_out = lsp;
            return at;
        }
        if (answer == SCRIPTS_ASK_WAIT)
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_hosts_wake, .seen = seen);
        }
        else if (answer == SCRIPTS_ASK_ENDED)
        {
            hosts_freed(at);
            cli_scripts_processes_end(lsp);
            EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = lsp);
        }
        else if (answer == SCRIPTS_ASK_START)
        {
            at = hosts_claimed(args->id);
            const int full = (at == CLI_SCRIPTS_HOSTS) && hosts_full();
            if (full)
            {
                mmgr_line_put(args->err_msg, cli_message("scripts.no-more-script-plugins"));
                return CLI_SCRIPTS_HOSTS;
            }
            if ((at < CLI_SCRIPTS_HOSTS) &&
                !EMBED_CALL(scripts_start, ScriptsCtx, .id = args->id, .at = at, .err_msg = args->err_msg))
            {
                return CLI_SCRIPTS_HOSTS;
            }
        }
    }
}

int cli_scripts_ask(const CliScriptsCfg *args)
{
    CliLsp *lsp = NULL;
    const unsigned int at = hosts_asked(args, &lsp);
    if (at == CLI_SCRIPTS_HOSTS)
    {
        return 0;
    }
    static const char *const s_sources[3] = {"command", "event", "server"};
    const unsigned long long params_capacity = args->length + (CLI_PATH_MAX_LEN * 2ULL);
    char *const asked_text = g_platform_guard->temporary_buf_alloc(params_capacity, g_cli_scripts_owner);
    VerbaLinea params = mmgr_line_over(asked_text, (asked_text != NULL) ? params_capacity : 0ULL);
    mmgr_line_put(&params, "{\"source\":\"");
    mmgr_line_put(&params, s_sources[(args->source < 3u) ? args->source : 0u]);
    mmgr_line_put(&params, "\",\"name\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &params,
               .text_bytes = (const unsigned char *)args->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_PATH_MAX_LEN}));
    mmgr_line_put(&params, ",\"value\":");
    mmgr_line_put_n(&params, (args->length > 0ULL) ? args->value : "null", (args->length > 0ULL) ? args->length : 4ULL);
    mmgr_line_put(&params, "}");
    ScriptsResources resources = {CLI_SCRIPTS_MEMORY_MIB << 20u, CLI_SCRIPTS_CPU_PERCENT,
                                  CLI_SCRIPTS_ASK_SECONDS * 1000ULL};
    (void)EMBED_CALL(cli_plugins_settings_of_table.of, CliPluginsSettingsOfCfg, .id = args->id,
                     .each = scripts_resources_read, .context = &resources);
    CliLspAnswer answer = {NULL, NULL, 0ULL};
    EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = args->id, .role = CLI_OVERSEER_PLUGIN,
               .event = CLI_OVERSEER_ASKED);
    const int answered =
        mmgr_line_ok(&params) && EMBED_CALL(cli_lsp_err_msg_length.request, CliLspErrMsgLengthCfg, .lsp = lsp,
                                            .method = "orior/ask", .params = params.out, .length = params.at,
                                            .wait = resources.ask_ms, .answer = &answer, .err_msg = args->err_msg);
    EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = args->id, .role = CLI_OVERSEER_PLUGIN,
               .event = CLI_OVERSEER_ANSWERED);
    if (answered && (args->answer != NULL))
    {
        mmgr_line_put_n(args->answer, answer.text, answer.size);
    }
    g_platform_guard->persistent_buf_release(answer.message, g_cli_servers_owner);
    g_platform_guard->persistent_buf_release(asked_text, g_cli_scripts_owner);
    // the end of the ask counted on the place where it still runs this server, and the host quiet from now
    const unsigned int place = hosts_entered(&lsp);
    if ((EMBED_ATOMIC_LOAD(&s_hosts[at].state) == SCRIPTS_HOST_RUNNING) && (s_hosts[at].lsp == lsp))
    {
        (void)EMBED_CALL(embed_atomic_u32_table.fetch_sub, EmbedAtomicU32FetchSubCfg, .word = &s_hosts[at].asks,
                         .value = 1u);
        EMBED_CALL(embed_atomic_word_table.store, EmbedAtomicWordStoreCfg, .word = &s_hosts[at].quiet_from,
                   .value = cli_clock_milliseconds());
    }
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_hosts_turnstiles, place);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = lsp);
    return answered;
}

int cli_scripts_running(const CliScriptsCfg *args)
{
    const unsigned int place = hosts_entered(&args);
    embed_u32 state = SCRIPTS_HOST_FREE;
    int naming = 0;
    const int found = (hosts_named(args->id, CLI_SCRIPTS_HOSTS, &state, &naming) < CLI_SCRIPTS_HOSTS) &&
                      (state == SCRIPTS_HOST_RUNNING);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_hosts_turnstiles, place);
    return found;
}

void cli_scripts_stop(const CliScriptsCfg *args)
{
    // the running host of the id taken out with one compare-and-swap, its server kept for the stop
    const unsigned int place = hosts_entered(&args);
    embed_u32 state = SCRIPTS_HOST_FREE;
    int naming = 0;
    const unsigned int at = hosts_named(args->id, CLI_SCRIPTS_HOSTS, &state, &naming);
    embed_u32 running = SCRIPTS_HOST_RUNNING;
    const int taken = (at < CLI_SCRIPTS_HOSTS) && (state == SCRIPTS_HOST_RUNNING) &&
                      EMBED_ATOMIC_CAS_32(&s_hosts[at].state, &running, SCRIPTS_HOST_STOPPING);
    CliLsp *const lsp = taken ? s_hosts[at].lsp : NULL;
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_hosts_turnstiles, place);
    if (taken)
    {
        hosts_freed(at);
        EMBED_CALL(scripts_state_stop, ScriptsCtx, .id = args->id, .lsp = lsp);
    }
}

// The id of each running host into `going`, of those that no ask used for the quiet time where `quiet`, inside a
// pass: how many
static unsigned int hosts_listed(char (*going)[CLI_NAME_MAX_LEN], int quiet, unsigned long long now_ms)
{
    unsigned int goes = 0u;
    const unsigned int place = hosts_entered(&goes);
    for (unsigned int at = 0u; at < CLI_SCRIPTS_HOSTS; at += 1u)
    {
        const unsigned long long from =
            EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg, .word = &s_hosts[at].quiet_from);
        const int idle = (EMBED_ATOMIC_LOAD(&s_hosts[at].asks) == 0u) && (now_ms >= from) &&
                         ((now_ms - from) >= CLI_SCRIPTS_QUIET_MS);
        if ((EMBED_ATOMIC_LOAD(&s_hosts[at].state) == SCRIPTS_HOST_RUNNING) && (!quiet || idle))
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = going[goes], .src = s_hosts[at].id, .cap = CLI_NAME_MAX_LEN});
            goes += 1u;
        }
    }
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_hosts_turnstiles, place);
    return goes;
}

void cli_scripts_quiet(const CliScriptsCfg *args)
{
    char going[CLI_SCRIPTS_HOSTS][CLI_NAME_MAX_LEN];
    const unsigned int goes = hosts_listed(going, 1, args->now_ms);
    for (unsigned int at = 0u; at < goes; at += 1u)
    {
        EMBED_CALL(cli_scripts.stop, CliScriptsCfg, .id = going[at]);
    }
}

void cli_scripts_end(void)
{
    char going[CLI_SCRIPTS_HOSTS][CLI_NAME_MAX_LEN];
    const unsigned int goes = hosts_listed(going, 0, 0ULL);
    for (unsigned int at = 0u; at < goes; at += 1u)
    {
        EMBED_CALL(cli_scripts.stop, CliScriptsCfg, .id = going[at]);
    }
}
