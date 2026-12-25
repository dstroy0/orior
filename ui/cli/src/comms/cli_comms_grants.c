// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_comms_grants.c: the calls of cli_comms_grants.h, with the steps that only they take
#include "cli_comms_grants.h"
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

// whether `channel` is within one of `part`'s grants from `from`, `granted_count` of them
int comms_granted(const CommsCtx *args)
{
    int granted = 0;
    for (unsigned int grant = 0u; (grant < args->granted_count) && !granted; grant += 1u)
    {
        char outer[NAME_MAX_LEN];
        outer[0] = '\0';
        if ((args->part->grants != NULL) && ((args->from + grant) < args->part->listens + args->part->send_grants))
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->part->grants,
                                    .offset = (unsigned long long)(args->from + grant) * NAME_MAX_LEN,
                                    .dst = outer,
                                    .bytes = NAME_MAX_LEN});
        }
        granted = EMBED_CALL(comms_inner.within, CommsInnerCfg, .inner = args->channel, .outer = outer);
    }
    return granted;
}

// the first of `required`, `count` of them, that no grant of `part` from `from`, `granted_count` of them, contains
// within it. NULL where a grant holds each
const char *comms_beyond(const CommsCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (!EMBED_CALL(comms_granted, CommsCtx, .part = args->part, .from = args->from,
                        .granted_count = args->granted_count, .channel = args->required[at]))
        {
            return args->required[at];
        }
    }
    return NULL;
}

// whether `channel` fits a channel's room. A channel comes off the wire from any part that joined, and every record of
// the comms holds a channel in a name's room
int comms_channel_fits(const char *channel)
{
    return cellul.len(&(CatenaFinitaCfg){.src = channel, .cap = NAME_MAX_LEN}) < NAME_MAX_LEN;
}

int comms_grants(const CommsGrantCfg *args)
{
    if ((cellul.eq(&(CatenaFinitaCfg){.src = args->grant, .other = "*", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->grant, .other = args->channel, .cap = POOL_BYTES})))
    {
        return 1;
    }
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->grant, .cap = POOL_BYTES});
    // a grant ending in a slash and a star names every channel under the name before it
    if ((length < 2u) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = args->grant + length - 2u, .other = "/*", .cap = POOL_BYTES})))
    {
        return 0;
    }
    const embed_word under = length - 2u;
    return EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->channel, .other_pointer = args->grant,
                      .size = under) &&
           (args->channel[under] == '/');
}

int comms_within(const CommsInnerCfg *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->outer, .other = "*", .cap = POOL_BYTES}))
    {
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->inner, .other = "*", .cap = POOL_BYTES}))
    {
        return 0;
    }
    char inner_under[NAME_MAX_LEN];
    char outer_under[NAME_MAX_LEN];
    const embed_word inner_length = cellul.len(&(CatenaFinitaCfg){.src = args->inner, .cap = POOL_BYTES});
    const embed_word outer_length = cellul.len(&(CatenaFinitaCfg){.src = args->outer, .cap = POOL_BYTES});
    const int inner_all =
        (inner_length >= 2u) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->inner + inner_length - 2u, .other = "/*", .cap = POOL_BYTES}));
    const int outer_all =
        (outer_length >= 2u) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->outer + outer_length - 2u, .other = "/*", .cap = POOL_BYTES}));
    if (inner_all && !outer_all)
    {
        return 0;
    }
    if (!inner_all)
    {
        return EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = args->outer, .channel = args->inner);
    }
    VerbaLinea inner_line = {inner_under, sizeof(inner_under), 0ULL};
    mmgr_line_put_n(&inner_line, args->inner, inner_length - 2u);
    mmgr_line_finish(&inner_line);
    VerbaLinea outer_line = {outer_under, sizeof(outer_under), 0ULL};
    mmgr_line_put_n(&outer_line, args->outer, outer_length - 2u);
    mmgr_line_finish(&outer_line);
    return (cellul.eq(&(CatenaFinitaCfg){.src = inner_under, .other = outer_under, .cap = POOL_BYTES})) ||
           EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = args->outer, .channel = inner_under);
}

// `part`'s grants from `grants_from`, `grants_count` of them, written joined by a comma, the word nothing where there
// are none
void comms_grants_put(const CommsViewCtx *args)
{
    if (args->grants_count == 0u)
    {
        mmgr_line_put(args->line, command_line_message("comms-view.nothing"));
        return;
    }
    for (unsigned int at = 0u; at < args->grants_count; at += 1u)
    {
        char grant[NAME_MAX_LEN];
        grant[0] = '\0';
        if ((args->part->grants != NULL) && ((args->grants_from + at) < args->part->listens + args->part->send_grants))
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->part->grants,
                                    .offset = (unsigned long long)(args->grants_from + at) * NAME_MAX_LEN,
                                    .dst = grant,
                                    .bytes = NAME_MAX_LEN});
        }
        mmgr_line_put(args->line, (at != 0u) ? ", " : "");
        mmgr_line_put(args->line, grant);
    }
}
