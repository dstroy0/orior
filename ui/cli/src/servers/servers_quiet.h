// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_quiet.h: the calls of servers_start.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in servers_start.c.
#ifndef SERVERS_SERVERS_QUIET_H
#define SERVERS_SERVERS_QUIET_H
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

typedef struct
{
    const Lsp *server;
    const ServerRunning *one;
    unsigned long long now;
    int waits;
    const char *path;
    char *language;
} ServersSaveCtx;

// One put to a store: its record, and whether it went in
typedef struct
{
    const KeyedKeyAdjacentCfg *put;
    int put_in;
} StoresPut;

// the quiet after which the watcher lets the running place `one` go, `now` the time
unsigned long long servers_save_quiet(const ServersSaveCtx *args);

// the put made, as a job of the stores ring
void servers_stores_put_job(void *context);

// the remove made, as a job of the stores ring
void servers_stores_removed_job(void *context);

// the clear made, as a job of the stores ring
void servers_stores_cleared_job(void *context);

#endif
