// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_comms_view.c: the calls of cli_comms_view.h, with the steps that only they take
#include "cli_comms_view.h"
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
#include "cli_comms_grants.h"
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "memoria_anularis/memoria_anularis.h"

// a counting line's bytes taken and let go, its flushed count the bytes of every text written to it
int comms_counted(void *context, const char *bytes, size_t size)
{
    (void)context;
    (void)bytes;
    (void)size;
    return 1;
}

// the place the next text of `line` starts at: the bytes it passed on and those it has
unsigned long long comms_place(const CommsViewCtx *args)
{
    return args->line->flushed + args->line->at;
}

// `count` written in its message: the message `word` where the count is one, else the message `words`
void comms_plural(const CommsViewCtx *args)
{
    command_line_message_put(&(MessageCfg){.id = (args->count == 1ULL) ? args->word : args->words,
                                           .out = args->line,
                                           .number_names = (const char *const[]){"count"},
                                           .numbers = (const unsigned long long[]){args->count},
                                           .number_count = 1u});
}

void comms_pane_begin(const CommsPaneCfg *args)
{
    EMBED_CALL(cli_requests_pane.begin, CliRequestsPaneCfg, .woken = args->woken);
}

const char *comms_pane_label(const CommsPaneCfg *args)
{
    static const char *const s_labels[COMMS_READ] = {"comms.channels", "comms.requests", "comms.network",
                                                     "comms.report", "comms.refresh"};
    const unsigned int place = args->at - COMMS_CHOOSE;
    const char *const label =
        ((args->at >= COMMS_CHOOSE) && (place < COMMS_READ)) ? command_line_message(s_labels[place]) : "";
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = 256ULL});
    return label;
}
