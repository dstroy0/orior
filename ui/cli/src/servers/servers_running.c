// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_running.c: the running servers, each with its toolchain's id, its program's name, its process and the files
// that it has open. Also the toolchains whose servers serve a language. Then servers stopped with no wait, each told to
// end on a thread of the servers'. Or every one stopped and waited on as the app closes.
//
// As another tree opens, the call lets go of every server and of what it stored of the tree. It tells each server that
// its settings changed, for it to request them again. A server taken out of the running ones takes the toolchains that
// failed with it. Thus one requested after this starts afresh
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/servers/servers_internal.h"

// A server to stop
typedef struct
{
    CliLsp *server;
} CliServersStopping;

// a server stopped and its reference given back, on a thread of the servers'
static void running_stop(const CliServersJobCfg *args)
{
    CliServersStopping stopping = {NULL};
    memor.cpy(&(MemoriaCfg){.dst = &stopping,
                            .src = args->job,
                            .bytes = (sizeof(stopping) <= args->size) ? sizeof(stopping) : (embed_word)args->size});
    EMBED_CALL(cli_lsp_context.stop, CliLspContextCfg, .lsp = stopping.server);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = stopping.server);
}

void cli_servers_stop_later(const CliServersPathLspCtx *args)
{
    const CliServersStopping stopping = {args->lsp};
    if (!EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = running_stop, .job = &stopping,
                    .size = sizeof(stopping)))
    {
        EMBED_CALL(running_stop, CliServersJobCfg, .job = &stopping, .size = sizeof(stopping));
    }
}

unsigned int cli_servers_running_taken(CliLsp **taken)
{
    unsigned int count = 0u;
    g_cli_servers.failed = 0u;
    g_cli_servers.restarted = 0u;
    for (unsigned int at = 0u; at < CLI_SERVERS_MAX; at += 1u)
    {
        if (g_cli_servers.running[at].used)
        {
            g_cli_servers.running[at].used = 0;
            taken[count] = g_cli_servers.running[at].lsp;
            count += 1u;
        }
    }
    return count;
}

// The servers taken out of their places: each server, and their count
typedef struct
{
    CliLsp *taken[CLI_SERVERS_MAX];
    unsigned int count;
} CliServersTaken;

// every running server taken out of its place, as a job of the servers' table
static void running_taken_job(void *context)
{
    // Explicit cast reads the context as the servers taken
    CliServersTaken *const servers = (CliServersTaken *)context;
    servers->count = cli_servers_running_taken(servers->taken);
}

static unsigned int cli_servers_list_run(const CliServersCfg *args)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; (at < CLI_SERVERS_MAX) && (count < args->capacity); at += 1u)
    {
        const CliServerRunning *const one = &g_cli_servers.running[at];
        if (!one->used)
        {
            continue;
        }
        const char *const program = (one->spec.program[0] != '\0') ? one->spec.program : one->spec.tool;
        VerbaLinea tool = {args->servers[count].tool, CLI_NAME_MAX_LEN, 0ULL};
        mmgr_line_put(&tool, one->spec.tool);
        (void)mmgr_line_finish(&tool);
        VerbaLinea named = {args->servers[count].program, CLI_NAME_MAX_LEN, 0ULL};
        mmgr_line_put(&named, program);
        (void)mmgr_line_finish(&named);
        // a process id fits the 32 bits the system gives it
        args->servers[count].pid =
            (unsigned int)EMBED_CALL(cli_lsp_size_type.pid, CliLspSizeTypeCfg, .lsp_read = one->lsp);
        count += 1u;
    }
    return count;
}

// One call of cli_servers_list as a job of the servers_table: its arguments, and its result as the job ends
typedef struct
{
    const CliServersCfg *args;
    unsigned int result;
} CliServersTableJobServersList;

// the job of cli_servers_list, run by the thread that holds the claim of the servers_table
static void cli_servers_list_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliServersTableJobServersList *const call = (CliServersTableJobServersList *)context;
    call->result = cli_servers_list_run(call->args);
}

unsigned int cli_servers_list(const CliServersCfg *args)
{
    CliServersTableJobServersList call = {args, 0};
    cli_servers_table_run(cli_servers_list_job, &call);
    return call.result;
}

unsigned int cli_servers_tools_for(const CliServersCapacityCfg *args)
{
    CliServerSpec spec_read;
    unsigned int found = 0u;
    for (unsigned int at = 0u; (at < args->count) && (found < args->capacity); at += 1u)
    {
        if (EMBED_CALL(cli_servers_language_internal.spec_for, CliServersLanguageCtx, .language = args->languages[at],
                       .spec = &spec_read))
        {
            VerbaLinea tool = {args->tools[found], CLI_NAME_MAX_LEN, 0ULL};
            mmgr_line_put(&tool, spec_read.tool);
            (void)mmgr_line_finish(&tool);
            found += 1u;
        }
    }
    return found;
}

void cli_servers_stop_all(void)
{
    // the servers taken out in a job, and each stopped after it
    CliServersTaken servers = {{NULL}, 0u};
    cli_servers_table_run(running_taken_job, &servers);
    const unsigned int reserved = servers.count;
    for (unsigned int at = 0u; at < reserved; at += 1u)
    {
        EMBED_CALL(cli_lsp_context.stop, CliLspContextCfg, .lsp = servers.taken[at]);
        EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = servers.taken[at]);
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
    for (unsigned int at = 0u; at < CLI_SERVERS_MAX; at += 1u)
    {
        CliServerRunning *const one = &g_cli_servers.running[at];
        int needed = !one->used || one->starting;
        for (unsigned int file = 0u; !needed && (file < idle->paths_count); file += 1u)
        {
            needed = EMBED_CALL(cli_lsp_path_out.has, CliLspPathOutCfg, .lsp = one->lsp, .path = idle->paths[file]);
        }
        if (!needed)
        {
            one->used = 0;
            idle->servers.taken[idle->servers.count] = one->lsp;
            idle->servers.count += 1u;
        }
    }
}

unsigned int cli_servers_stop_idle(const CliServersPathsCfg *args)
{
    // the servers taken out in a job, and each stopped on a thread of the servers' after it
    CliServersIdle idle = {args->paths, args->count, {{NULL}, 0u}};
    cli_servers_table_run(running_idle_job, &idle);
    for (unsigned int at = 0u; at < idle.servers.count; at += 1u)
    {
        EMBED_CALL(cli_servers_path_lsp_internal.stop_later, CliServersPathLspCtx, .lsp = idle.servers.taken[at]);
    }
    return idle.servers.count;
}

void cli_servers_let_go(void)
{
    cli_servers_check_let_go();
    EMBED_CALL(cli_servers_store_cleared, CliKeyedNameCfg, .keyed_out = &g_cli_servers_published);
    EMBED_CALL(cli_servers_store_cleared, CliKeyedNameCfg, .keyed_out = &g_cli_servers_texts);
    EMBED_CALL(cli_servers_store_cleared, CliKeyedNameCfg, .keyed_out = &g_cli_servers_parses);
    // the servers taken out in a job, and each stopped after it
    CliServersTaken servers = {{NULL}, 0u};
    cli_servers_table_run(running_taken_job, &servers);
    const unsigned int reserved = servers.count;
    for (unsigned int at = 0u; at < reserved; at += 1u)
    {
        EMBED_CALL(cli_servers_path_lsp_internal.stop_later, CliServersPathLspCtx, .lsp = servers.taken[at]);
    }
}
