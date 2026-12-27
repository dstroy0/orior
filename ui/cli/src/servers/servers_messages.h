// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_messages.h: the calls of servers_start.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in servers_start.c.
#ifndef SERVERS_SERVERS_MESSAGES_H
#define SERVERS_SERVERS_MESSAGES_H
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

// whether `length` bytes of JSON contain an array with no items
int servers_recv_empty_array(const ServersRecvCtx *args);

// an edit the server requests passed on as each file's edits
void servers_recv_edit(const ServersRecvCtx *args);

// each setting the server requests: Python's and its analysis given, every other left to its own default
void servers_recv_configuration(const ServersRecvCtx *args);

// the message of a server's report, EMBED_NULL where it has none
const char *servers_emit_message_get(const ServersEmitCtx *args);

// whether the text stored as `entry`, names one to a line, contains a certain line. That line is `length` bytes of
// `required`, then `also` where the caller gives it, read in its cell
int servers_emit_has_line(const ServersEmitCtx *args);

// the attribute and the class that a report of a server names, where a class has no such attribute (servers_start.c).
// Pyright writes it as `Cannot access attribute "name" for class "Class*"`. Each comes with its size. The return is 1,
// or 0 where the report is none
int servers_attribute_get(const ServersLengthCtx *args);

// whether a server's report that a name has no definition names one of `names`, as pyright writes it:
// `"name" is not defined`
int servers_emit_free(const ServersEmitCtx *args);

// a name a build tool gives a file counted with the break after it
void servers_emit_name_measured(const EachNameSizeCfg *args);

// a name a build tool gives a file put on its own line
void servers_emit_name_append(const EachNameSizeCfg *args);

// the diagnostics in the array `array` of `json`: its count, 0 where it is no array
unsigned int servers_emit_array_count(const ServersEmitCtx *args);

// a file recorded among those whose server reports an attribute, where it does. The code puts its key, then its URI,
// each ended by a 0, on the line that is `context`
void servers_emit_reporting(const EachKeyedEntryCfg *args);

#endif
