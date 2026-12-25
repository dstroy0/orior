// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_comms_grants.h: the calls of cli_comms.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in cli_comms.c.
#ifndef COMMS_CLI_COMMS_GRANTS_H
#define COMMS_CLI_COMMS_GRANTS_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/container/container.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/network/comms/comms.h"
#include "../../../../includes/network/comms/comms_internal.h"
#include "../../../../includes/network/comms/interface_internal.h"
#include "../../../../includes/network/comms/interface_serve.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/rings.h"
#include "../../../../includes/program/machine/net.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../requests/requests.h"
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "memoria_anularis/memoria_anularis.h"

typedef struct
{
    const char *key;
    const char *const *required;
    unsigned int count;
    const CommsPart *part;
    unsigned int from;
    unsigned int granted_count;
    const char *channel;
    unsigned int traffic_at;
    const char *from_name;
    const char *body;
    unsigned long long size;
    unsigned int part_at;
    int refused;
} CommsCtx;

// An item of the Channels view: its type, and the part's or the channel's place in the layer's tables. Also its name,
// status and detail as offsets into the text, with their bytes. Last, the first of its messages, how many are under it,
// and whether it refused a message
typedef struct
{
    unsigned int type;
    unsigned int index;
    unsigned long long name;
    unsigned long long name_length;
    unsigned long long status;
    unsigned long long status_length;
    unsigned long long detail;
    unsigned long long detail_length;
    unsigned int message_first;
    unsigned int messages;
    int refused;
} CommsItem;

// A message stored under a channel opened: its sender and its body as offsets into the text and their bytes
typedef struct
{
    unsigned long long from;
    unsigned long long from_length;
    unsigned long long body;
    unsigned long long body_length;
} CommsMessage;

typedef struct
{
    VerbaLinea *line;
    unsigned int *order;
    unsigned int parts;
    unsigned int channels;
    CommsItem *item;
    CommsMessage *message;
    unsigned int messages_max;
    unsigned int *messages_out;
    unsigned long long offset;
    unsigned long long count;
    const char *word;
    const char *words;
    const CommsPart *part;
    unsigned int grants_from;
    unsigned int grants_count;
    const char *channel;
    unsigned int at;
    unsigned int key;
    char *name_out;
} CommsViewCtx;

// whether `channel` is within one of `part`'s grants from `from`, `granted_count` of them
int comms_granted(const CommsCtx *args);

// the first of `required`, `count` of them, that no grant of `part` from `from`, `granted_count` of them, contains
// within it. NULL where a grant holds each
const char *comms_beyond(const CommsCtx *args);

// whether `channel` fits a channel's room. A channel comes off the wire from any part that joined, and every record of
// the comms holds a channel in a name's room
int comms_channel_fits(const char *channel);

// `part`'s grants from `grants_from`, `grants_count` of them, written joined by a comma, the word nothing where there
// are none
void comms_grants_put(const CommsViewCtx *args);

#endif
