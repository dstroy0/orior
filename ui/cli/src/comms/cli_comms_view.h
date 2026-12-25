// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_comms_view.h: the calls of cli_comms.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in cli_comms.c.
#ifndef COMMS_CLI_COMMS_VIEW_H
#define COMMS_CLI_COMMS_VIEW_H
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
int comms_counted(void *context, const char *bytes, size_t size);

// the place the next text of `line` starts at: the bytes it passed on and those it has
unsigned long long comms_place(const CommsViewCtx *args);

// `count` written in its message: the message `word` where the count is one, else the message `words`
void comms_plural(const CommsViewCtx *args);

#endif
