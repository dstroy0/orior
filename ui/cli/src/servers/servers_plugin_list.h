// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_plugin_list.h: the calls of servers_start.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in servers_start.c.
#ifndef SERVERS_SERVERS_PLUGIN_LIST_H
#define SERVERS_SERVERS_PLUGIN_LIST_H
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

// the protocol's name of `language` for the plugin's server. It is its own where the server serves `*`, every language,
// and `ids` names no other for it. EMBED_NULL where it does not serve it
const char *servers_plugins_by_name(const ServersPluginsCtx *args);

// the languages of the plugin's `server` read into its place: each name, and its name in the protocol from `ids`
void servers_plugins_languages_read(const Json *json, unsigned int server, CliPluginServer *plugin);

// The methods of the array `methods` of the server `server` in `json` into `names`, LSP_METHODS at most, and their
// count into `count`. A server with no array takes no method. 1, or 0 with why given where the member is no array of
// strings or it has more than LSP_METHODS
int servers_plugins_methods_read(const Json *json, unsigned int server, const char **names, unsigned int *count,
                                 VerbaLinea *err_msg);

// a file that the editor has open, kept by its path with its text. The call runs in a job of the stores ring
void servers_plugins_open_kept(const EachKeyedEntryCfg *args);

#endif
