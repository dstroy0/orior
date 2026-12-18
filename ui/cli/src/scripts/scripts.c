// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scripts.c: the hosts of the script plugins (scripts.h). A host is a language server to the LSP client. Its process is
// Node, with the program host.js, written into orior's own folder and read from there. Node starts with its permission
// model, and host.js is the only file that it reads. The plugin's code, its id and the state that it keeps go to the
// host in `initialize`.
//
// The host reports to the overseer as a plugin, under the plugin's id, within its resources. A watcher thread stops
// each host after a quiet, and the state that the plugin keeps goes into plugin_state/<id>.json first
#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/pool/pool.h"
#include "../machine/overseer.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/plugins/plugins.h"
#include "../../../../includes/executables/executables.h"
#include "../../../../includes/servers/lsp.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "scripts_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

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

// the states of a host's place: free, named for a plugin whose host starts, and running
#define SCRIPTS_HOST_FREE 0u
#define SCRIPTS_HOST_STARTING 1u
#define SCRIPTS_HOST_RUNNING 2u

// One host: the state of its place, its plugin's id, the server it runs as, the asks under way, and when the last ask
// ended
typedef struct
{
    unsigned int state;
    char id[CLI_NAME_MAX_LEN];
    CliLsp *lsp;
    unsigned int asks;
    unsigned long long quiet_from;
} ScriptsHost;

// The resources of a plugin: its working set in bytes, its share of one processor in percent, and the milliseconds of
// one ask
typedef struct
{
    unsigned long long memory_bytes;
    unsigned int cpu_percent;
    unsigned long long ask_ms;
} ScriptsResources;

// The hosts, 1 once a start claimed the watcher, and the ring of their jobs. Only a job reads and writes the places and
// the claim. Then the wake that each move of a state wakes, and the watcher
static ScriptsHost s_hosts[CLI_SCRIPTS_HOSTS];
static int s_watching;
static CliJobRing s_hosts_jobs = CLI_JOB_RING_INIT(s_hosts_jobs);
static CliWake s_hosts_wake = CLI_WAKE_INIT;
static CliThread s_watcher;

// The time of each plugin's asks, in the order of each plugin's first ask, and their count. Then the asks of plugins
// past the bound. Only a job of the hosts reads and writes them
static CliScriptsTimed s_timed[CLI_SCRIPTS_TIMED];
static unsigned int s_timed_count;
static unsigned long long s_untimed;

// What one look at the hosts found for an ask. That is its host to use, or a host that starts to wait out, or an ended
// host that the look took out. Else the look named a free place for the ask to start, or found no place free
#define SCRIPTS_ASK_USE 0u
#define SCRIPTS_ASK_WAIT 1u
#define SCRIPTS_ASK_ENDED 2u
#define SCRIPTS_ASK_START 3u
#define SCRIPTS_ASK_FULL 4u

// One job on the hosts: the plugin, the place and the host that the job looks at, the server, and the time. Then come
// three flags: a read keeps the server, a find takes the place out, and a list takes only the quiet hosts. Last come
// the list of ids and the result as the job ends
typedef struct
{
    const char *id;
    unsigned int at;
    ScriptsHost *host;
    CliLsp *lsp;
    unsigned long long now_ms;
    int keep;
    int take;
    int quiet;
    char (*going)[CLI_NAME_MAX_LEN];
    char *id_out;
    unsigned long long spent_ms;
    CliScriptsTimed *timed_out;
    unsigned long long untimed;
    unsigned int result;
} ScriptsHostsJob;

// the job of a timed ask: `spent_ms` added to the record of the plugin `id`. The plugin's first ask makes its record,
// and an ask of a plugin past the bound adds to the count of untimed asks
static void hosts_timed_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const ScriptsHostsJob *const call = (const ScriptsHostsJob *)context;
    unsigned int at = 0u;
    while ((at < s_timed_count) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = s_timed[at].id, .other = call->id, .cap = CLI_NAME_MAX_LEN}))
    {
        at += 1u;
    }
    if (at == CLI_SCRIPTS_TIMED)
    {
        s_untimed += 1ULL;
        return;
    }
    CliScriptsTimed *const timed = &s_timed[at];
    if (at == s_timed_count)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = timed->id, .src = call->id, .cap = CLI_NAME_MAX_LEN});
        timed->asks = 0ULL;
        timed->spent_ms = 0ULL;
        timed->most_ms = 0ULL;
        s_timed_count += 1u;
    }
    timed->asks += 1ULL;
    timed->spent_ms += call->spent_ms;
    timed->most_ms = (call->spent_ms > timed->most_ms) ? call->spent_ms : timed->most_ms;
}

// the job of a read of the times: each record copied into `timed_out`, the count of records into `result`, and the
// count of untimed asks into `untimed`
static void hosts_timed_read_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsHostsJob *const call = (ScriptsHostsJob *)context;
    memor.cpy(&(MemoriaCfg){.dst = call->timed_out,
                            .src = s_timed,
                            .bytes = (embed_word)s_timed_count * (embed_word)sizeof(CliScriptsTimed)});
    call->result = s_timed_count;
    call->untimed = s_untimed;
}

// the job of a look for an ask of the plugin `id`. A running host that lives is kept for the ask, with its ask
// counted. The job frees a running host whose process ended, and its server goes to the ask to give back. Where no
// place names the plugin, the job names the first free place for it. The result is the look's answer, with the place
// and the server into `at` and `lsp`
static void hosts_looked_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsHostsJob *const call = (ScriptsHostsJob *)context;
    unsigned int at = 0u;
    while ((at < CLI_SCRIPTS_HOSTS) &&
           ((s_hosts[at].state == SCRIPTS_HOST_FREE) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = s_hosts[at].id, .other = call->id, .cap = CLI_NAME_MAX_LEN})))
    {
        at += 1u;
    }
    call->at = at;
    if ((at < CLI_SCRIPTS_HOSTS) && (s_hosts[at].state == SCRIPTS_HOST_STARTING))
    {
        call->result = SCRIPTS_ASK_WAIT;
        return;
    }
    if (at < CLI_SCRIPTS_HOSTS)
    {
        call->lsp = s_hosts[at].lsp;
        call->result =
            EMBED_CALL(cli_lsp_context.alive, CliLspContextCfg, .lsp = call->lsp) ? SCRIPTS_ASK_USE : SCRIPTS_ASK_ENDED;
        if (call->result == SCRIPTS_ASK_USE)
        {
            EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = call->lsp);
            s_hosts[at].asks += 1u;
        }
        else
        {
            s_hosts[at].lsp = NULL;
            s_hosts[at].state = SCRIPTS_HOST_FREE;
        }
        return;
    }
    at = 0u;
    while ((at < CLI_SCRIPTS_HOSTS) && (s_hosts[at].state != SCRIPTS_HOST_FREE))
    {
        at += 1u;
    }
    call->at = at;
    call->result = (at < CLI_SCRIPTS_HOSTS) ? SCRIPTS_ASK_START : SCRIPTS_ASK_FULL;
    if (at < CLI_SCRIPTS_HOSTS)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_hosts[at].id, .src = call->id, .cap = CLI_NAME_MAX_LEN});
        s_hosts[at].lsp = NULL;
        s_hosts[at].asks = 0u;
        s_hosts[at].quiet_from = 0ULL;
        s_hosts[at].state = SCRIPTS_HOST_STARTING;
    }
}

// the job of a free: the place `at` given back
static void hosts_freed_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const ScriptsHostsJob *const call = (const ScriptsHostsJob *)context;
    s_hosts[call->at].lsp = NULL;
    s_hosts[call->at].state = SCRIPTS_HOST_FREE;
}

// the job of a start that ended well: the place `at` running as the server `lsp`, quiet from `now_ms`. The result is
// 1 where this start claimed the watcher
static void hosts_started_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsHostsJob *const call = (ScriptsHostsJob *)context;
    s_hosts[call->at].lsp = call->lsp;
    s_hosts[call->at].quiet_from = call->now_ms;
    s_hosts[call->at].state = SCRIPTS_HOST_RUNNING;
    call->result = !s_watching;
    s_watching = 1;
}

// the job of a watcher that the system refused: the claim given back for the next start
static void hosts_unwatched_job(void *context)
{
    (void)context;
    s_watching = 0;
}

// the job of the end of an ask: the ask counted off the place `at` where it still runs the server `lsp`, and the host
// quiet from `now_ms`
static void hosts_answered_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const ScriptsHostsJob *const call = (const ScriptsHostsJob *)context;
    if ((s_hosts[call->at].state == SCRIPTS_HOST_RUNNING) && (s_hosts[call->at].lsp == call->lsp))
    {
        s_hosts[call->at].asks -= 1u;
        s_hosts[call->at].quiet_from = call->now_ms;
    }
}

// the job of an end: the place `at` freed where it still runs the server `lsp`. The result is 1 where the job freed
// it. The caller then gives back the place's hold on the server
static void hosts_ended_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsHostsJob *const call = (ScriptsHostsJob *)context;
    call->result =
        ((s_hosts[call->at].state == SCRIPTS_HOST_RUNNING) && (s_hosts[call->at].lsp == call->lsp)) ? 1u : 0u;
    if (call->result != 0u)
    {
        s_hosts[call->at].lsp = NULL;
        s_hosts[call->at].state = SCRIPTS_HOST_FREE;
    }
}

// the job of a find: the place of the running host of the plugin `id` into `at`. The result is 1, or 0 where none
// runs. Where `take` is 1, the job takes the place out and its server goes into `lsp`
static void hosts_running_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsHostsJob *const call = (ScriptsHostsJob *)context;
    call->result = 0u;
    for (unsigned int at = 0u; (call->result == 0u) && (at < CLI_SCRIPTS_HOSTS); at += 1u)
    {
        if ((s_hosts[at].state == SCRIPTS_HOST_RUNNING) &&
            cellul.eq(&(CatenaFinitaCfg){.src = s_hosts[at].id, .other = call->id, .cap = CLI_NAME_MAX_LEN}))
        {
            call->at = at;
            call->result = 1u;
        }
    }
    if ((call->result != 0u) && call->take)
    {
        call->lsp = s_hosts[call->at].lsp;
        s_hosts[call->at].lsp = NULL;
        s_hosts[call->at].state = SCRIPTS_HOST_FREE;
    }
}

// the job of a list: the id of each running host into `going`, of those that no ask used for the quiet time where
// `quiet`. The result is how many
static void hosts_listed_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsHostsJob *const call = (ScriptsHostsJob *)context;
    call->result = 0u;
    for (unsigned int at = 0u; at < CLI_SCRIPTS_HOSTS; at += 1u)
    {
        const unsigned long long from = s_hosts[at].quiet_from;
        const int idle =
            (s_hosts[at].asks == 0u) && (call->now_ms >= from) && ((call->now_ms - from) >= CLI_SCRIPTS_QUIET_MS);
        if ((s_hosts[at].state == SCRIPTS_HOST_RUNNING) && (!call->quiet || idle))
        {
            (void)cellul.copy(
                &(CatenaFinitaCfg){.dst = call->going[call->result], .src = s_hosts[at].id, .cap = CLI_NAME_MAX_LEN});
            call->result += 1u;
        }
    }
}

// The job of a read of one host. Its plugin's id goes into `id_out`, sized for CLI_NAME_MAX_LEN. Its server goes into
// `lsp`, NULL where the place is free. Where `keep` is 1, the server goes to the caller only where the host runs, and
// the job keeps it for the caller
static void hosts_read_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsHostsJob *const call = (ScriptsHostsJob *)context;
    const int running = call->host->state == SCRIPTS_HOST_RUNNING;
    call->lsp = (call->host->state != SCRIPTS_HOST_FREE) ? call->host->lsp : NULL;
    if (call->id_out != NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = call->id_out, .src = call->host->id, .cap = CLI_NAME_MAX_LEN});
    }
    if (call->keep && running && (call->lsp != NULL))
    {
        EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = call->lsp);
    }
    else if (call->keep)
    {
        call->lsp = NULL;
    }
}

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

// the place `at` given back free as a job of the hosts, and each wait on a state woken
static void hosts_freed(unsigned int at)
{
    ScriptsHostsJob call = {.at = at};
    cli_job_ring_run(&s_hosts_jobs, hosts_freed_job, &call);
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
// server, which a job of the hosts copies. A line that the plugin logs goes nowhere
static void scripts_recv(const CliLspRecvCfg *args)
{
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->method, .other = "orior/call", .cap = 16u}))
    {
        return;
    }
    char id[CLI_NAME_MAX_LEN];
    // Explicit cast reads the context as the host's place that the start gave the server
    ScriptsHostsJob read = {.host = (ScriptsHost *)args->context, .id_out = id};
    cli_job_ring_run(&s_hosts_jobs, hosts_read_job, &read);
    EMBED_CALL(cli_scripts_internal.call, CliScriptsCallCtx, .id = id, .lsp = read.lsp, .params = args->params,
               .size = args->size, .answer = args->answer);
}

// the host of the overseer's record ended at once, past one of its plugin's limits
static void scripts_overseen_end(void *context)
{
    // Explicit cast reads the context as the host's place that the start gave the overseer
    ScriptsHostsJob read = {.host = (ScriptsHost *)context, .keep = 1};
    cli_job_ring_run(&s_hosts_jobs, hosts_read_job, &read);
    CliLsp *const lsp = read.lsp;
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
    g_platform_guard->buf_release((void *)(embed_word)state, g_cli_scripts_owner);
    g_platform_guard->buf_release(code_text, g_cli_scripts_owner);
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
    g_platform_guard->buf_release(options_text, g_cli_scripts_owner);
    if (lsp == NULL)
    {
        hosts_freed(args->at);
        return 0;
    }
    ScriptsHostsJob started = {.at = args->at, .lsp = lsp, .now_ms = cli_clock_milliseconds()};
    cli_job_ring_run(&s_hosts_jobs, hosts_started_job, &started);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_hosts_wake);
    EMBED_CALL(cli_overseer.limits, CliOverseerCfg, .name = args->id, .memory_bytes = resources.memory_bytes,
               .cpu_percent = resources.cpu_percent, .ask_ms = resources.ask_ms, .end = scripts_overseen_end,
               .context = &s_hosts[args->at]);
    // the first start claims the watcher, and a start that the system refused gives the claim back
    if (started.result != 0u)
    {
        s_watcher = (CliThread){scripts_watch, NULL, 0u};
        if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_watcher))
        {
            cli_job_ring_run(&s_hosts_jobs, hosts_unwatched_job, NULL);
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
    g_platform_guard->buf_release(answer.message, g_cli_servers_owner);
    cli_scripts_processes_end(args->lsp);
    EMBED_CALL(cli_lsp_context.stop, CliLspContextCfg, .lsp = args->lsp);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = args->lsp);
}

// The host of an ask found running, its server kept for the ask and its ask counted. A host whose process ended,
// past a limit or of itself, gives its place back, and the ask starts the plugin's host again. Where the plugin's host
// starts, the ask waits for it. The place, or CLI_SCRIPTS_HOSTS with why given
static unsigned int hosts_asked(const CliScriptsCfg *args, CliLsp **lsp_out)
{
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_hosts_wake);
        ScriptsHostsJob look = {.id = args->id, .at = CLI_SCRIPTS_HOSTS};
        cli_job_ring_run(&s_hosts_jobs, hosts_looked_job, &look);
        if (look.result == SCRIPTS_ASK_USE)
        {
            *lsp_out = look.lsp;
            return look.at;
        }
        if (look.result == SCRIPTS_ASK_FULL)
        {
            mmgr_line_put(args->err_msg, cli_message("scripts.no-more-script-plugins"));
            return CLI_SCRIPTS_HOSTS;
        }
        if (look.result == SCRIPTS_ASK_WAIT)
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_hosts_wake, .seen = seen);
        }
        else if (look.result == SCRIPTS_ASK_ENDED)
        {
            EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_hosts_wake);
            cli_scripts_processes_end(look.lsp);
            EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = look.lsp);
        }
        else if (!EMBED_CALL(scripts_start, ScriptsCtx, .id = args->id, .at = look.at, .err_msg = args->err_msg))
        {
            return CLI_SCRIPTS_HOSTS;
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
    const unsigned long long params_capacity = args->length + args->fields_length + (CLI_PATH_MAX_LEN * 2ULL);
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
    if (args->fields_length > 0ULL)
    {
        mmgr_line_put(&params, ",\"fields\":");
        mmgr_line_put_n(&params, args->fields, args->fields_length);
    }
    mmgr_line_put(&params, "}");
    ScriptsResources resources = {CLI_SCRIPTS_MEMORY_MIB << 20u, CLI_SCRIPTS_CPU_PERCENT,
                                  CLI_SCRIPTS_ASK_SECONDS * 1000ULL};
    (void)EMBED_CALL(cli_plugins_settings_of_table.of, CliPluginsSettingsOfCfg, .id = args->id,
                     .each = scripts_resources_read, .context = &resources);
    CliLspAnswer answer = {NULL, NULL, 0ULL};
    EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = args->id, .role = CLI_OVERSEER_PLUGIN,
               .event = CLI_OVERSEER_ASKED);
    const unsigned long long asked_ms = cli_clock_milliseconds();
    const int answered =
        mmgr_line_ok(&params) && EMBED_CALL(cli_lsp_err_msg_length.request, CliLspErrMsgLengthCfg, .lsp = lsp,
                                            .method = "orior/ask", .params = params.out, .length = params.at,
                                            .wait = resources.ask_ms, .answer = &answer, .err_msg = args->err_msg);
    // the time of the plugin's code for this ask, the start of its host aside
    ScriptsHostsJob timed = {.id = args->id, .spent_ms = cli_clock_milliseconds() - asked_ms};
    cli_job_ring_run(&s_hosts_jobs, hosts_timed_job, &timed);
    EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = args->id, .role = CLI_OVERSEER_PLUGIN,
               .event = CLI_OVERSEER_ANSWERED);
    // An ask past its seconds ends the host at once, as the overseer's tick ends a host past a limit. The tick cannot
    // do it, because the end of the wait clears the ask. The place goes free first, because the system can report the
    // process's end late. Thus the next ask starts the host again and does not find the ended one.
    //
    // A host that ends during its ask, as Node ends a host past its memory, takes the same end and the same notice
    if (!answered && (answer.timed_out || !EMBED_CALL(cli_lsp_context.alive, CliLspContextCfg, .lsp = lsp)))
    {
        ScriptsHostsJob taken = {.at = at, .lsp = lsp};
        cli_job_ring_run(&s_hosts_jobs, hosts_ended_job, &taken);
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_hosts_wake);
        cli_scripts_processes_end(lsp);
        EMBED_CALL(cli_lsp_context.kill, CliLspContextCfg, .lsp = lsp);
        if (taken.result != 0u)
        {
            EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = lsp);
        }
        EMBED_CALL(cli_overseer.report, CliOverseerCfg, .name = args->id, .event = CLI_OVERSEER_ENDED);
        char text[CLI_NAME_MAX_LEN + CLI_ERR_MSG_MAX_LEN + 16u];
        VerbaLinea notice = {text, sizeof(text), 0ULL};
        mmgr_line_put(&notice, args->id);
        mmgr_line_put(&notice, " ended: ");
        mmgr_line_put_n(&notice, args->err_msg->out, mmgr_line_ok(args->err_msg) ? args->err_msg->at : 0ULL);
        (void)mmgr_line_finish(&notice);
        cli_notice_post(&(CliNoticesCfg){.text = text, .failed = 1, .name = args->id});
        // the notice tells why, and the caller posts no second notice
        args->err_msg->at = 0ULL;
    }
    if (answered && (args->answer != NULL))
    {
        mmgr_line_put_n(args->answer, answer.text, answer.size);
    }
    g_platform_guard->buf_release(answer.message, g_cli_servers_owner);
    g_platform_guard->buf_release(asked_text, g_cli_scripts_owner);
    // the end of the ask counted on the place where it still runs this server, and the host quiet from now
    ScriptsHostsJob ended = {.at = at, .lsp = lsp, .now_ms = cli_clock_milliseconds()};
    cli_job_ring_run(&s_hosts_jobs, hosts_answered_job, &ended);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = lsp);
    return answered;
}

// the order of two records of time: the record whose code took more milliseconds comes first
static int scripts_slower(const void *left, const void *right)
{
    // Explicit cast reads each element of the sort as a record of time
    const CliScriptsTimed *const left_timed = (const CliScriptsTimed *)left;
    // Explicit cast reads each element of the sort as a record of time
    const CliScriptsTimed *const right_timed = (const CliScriptsTimed *)right;
    return (left_timed->spent_ms < right_timed->spent_ms) ? 1
                                                          : ((left_timed->spent_ms > right_timed->spent_ms) ? -1 : 0);
}

unsigned int cli_scripts_timed(const CliScriptsCfg *args)
{
    ScriptsHostsJob read = {.timed_out = args->timed_out};
    cli_job_ring_run(&s_hosts_jobs, hosts_timed_read_job, &read);
    *args->untimed_out = read.untimed;
    // the merges of the sort write a temporary cell of the records' count, given back before the call returns
    const unsigned long long bytes = (unsigned long long)read.result * sizeof(CliScriptsTimed);
    void *const scratch = (read.result > 1u) ? g_platform_guard->temporary_buf_alloc(bytes, g_cli_scripts_owner) : NULL;
    const int sorted = (read.result < 2u) || memor.sort(&(MemoriaCfg){.dst = args->timed_out,
                                                                      .scratch = scratch,
                                                                      .bytes = sizeof(CliScriptsTimed),
                                                                      .count = read.result,
                                                                      .order = scripts_slower});
    g_platform_guard->buf_release(scratch, g_cli_scripts_owner);
    return sorted ? read.result : 0u;
}

int cli_scripts_running(const CliScriptsCfg *args)
{
    ScriptsHostsJob found = {.id = args->id};
    cli_job_ring_run(&s_hosts_jobs, hosts_running_job, &found);
    return found.result != 0u;
}

void cli_scripts_stop(const CliScriptsCfg *args)
{
    // the running host of the id taken out in one job, its server kept for the stop
    ScriptsHostsJob taken = {.id = args->id, .take = 1};
    cli_job_ring_run(&s_hosts_jobs, hosts_running_job, &taken);
    if (taken.result != 0u)
    {
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_hosts_wake);
        EMBED_CALL(scripts_state_stop, ScriptsCtx, .id = args->id, .lsp = taken.lsp);
    }
}

// The id of each running host into `going`, as one job of the hosts. Where `quiet` is 1, only the hosts that no ask
// used for the quiet time go in. How many go in
static unsigned int hosts_listed(char (*going)[CLI_NAME_MAX_LEN], int quiet, unsigned long long now_ms)
{
    ScriptsHostsJob listed = {.now_ms = now_ms, .quiet = quiet, .going = going};
    cli_job_ring_run(&s_hosts_jobs, hosts_listed_job, &listed);
    return listed.result;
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
    cli_scripts_panels_end();
}
