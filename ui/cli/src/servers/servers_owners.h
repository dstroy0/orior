// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_owners.h: the calls of servers_start.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in servers_start.c.
#ifndef SERVERS_SERVERS_OWNERS_H
#define SERVERS_SERVERS_OWNERS_H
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
#include "servers_paths.h"
#include "servers_plugin_list.h"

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
void servers_own_check(const ServersOwnCtx *args);

// a name a build tool gives a file put on its own line
void servers_own_name_append(const EachNameSizeCfg *args);

#endif
