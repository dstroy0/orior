// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_quiet.c: the calls of servers_quiet.h, with the steps that only they take
#include "servers_quiet.h"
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
#include "servers_launch.h"
#include "servers_messages.h"
#include "servers_owners.h"
#include "servers_paths.h"
#include "servers_plugin_list.h"

// A server to stop
typedef struct
{
    Lsp *server;
} CliServersStopping;

static void running_stop(const ServersJobCfg *args);
EMBED_INLINE unsigned int save_requests_recent(const ServersSaveCtx *args);

// a server stopped and its reference given back, on a thread of the servers'
static void running_stop(const ServersJobCfg *args)
{
    CliServersStopping stopping = {EMBED_NULL};
    memor.cpy(&(MemoriaCfg){.dst = &stopping,
                            .src = args->job,
                            .bytes = (EMBED_SIZEOF(stopping) <= args->size) ? EMBED_SIZEOF(stopping)
                                                                            : (embed_word)args->size});
    EMBED_CALL(lsp_context.stop, LspContextCfg, .lsp = stopping.server);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = stopping.server);
}

void servers_stop_later(const ServersPathLspCtx *args)
{
    const CliServersStopping stopping = {args->lsp};
    if (!EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = running_stop, .job = &stopping,
                    .size = EMBED_SIZEOF(stopping)))
    {
        EMBED_CALL(running_stop, ServersJobCfg, .job = &stopping, .size = EMBED_SIZEOF(stopping));
    }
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
unsigned long long servers_save_quiet(const ServersSaveCtx *args)
{
    const unsigned long long earned =
        SERVERS_QUIET_MIN + ((unsigned long long)save_requests_recent(args) * SERVERS_QUIET_EACH);
    return (earned < SERVERS_QUIET_MAX) ? earned : SERVERS_QUIET_MAX;
}

// the put made, as a job of the stores ring
void servers_stores_put_job(void *context)
{
    // Explicit cast reads the context as the put
    StoresPut *const put = (StoresPut *)context;
    put->put_in = keyed_append(put->put);
}

// the remove made, as a job of the stores ring
void servers_stores_removed_job(void *context)
{
    // Explicit cast reads the context as the remove's record
    keyed_remove((const KeyedKeyAdjacentCfg *)context);
}

// the clear made, as a job of the stores ring
void servers_stores_cleared_job(void *context)
{
    // Explicit cast reads the context as the clear's record
    keyed_clear((const KeyedNameCfg *)context);
}

void servers_report_release(const ServersReportCfg *args)
{
    if (args->report != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->report, g_servers_owner);
    }
}
