// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// comms_view.h: the calls of comms.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in comms.c.
#ifndef COMMS_VIEW_H
#define COMMS_VIEW_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/job_ring/job_ring.h"
#include "../../base/pool/pool.h"
#include "../../program/command_line/command_line_base.h"
#include "../../program/command_line/rings.h"
#include "../../text/json_tree/json_tree.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"
#include "comms.h"
#include "comms_grants.h"
#include "comms_internal.h"
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "interface_internal.h"
#include "interface_serve.h"
#include "memoria_anularis/memoria_anularis.h"

// a counting line's bytes taken and let go, its flushed count the bytes of every text written to it
int comms_counted(void *context, const char *bytes, embed_word size);

// the place the next text of `line` starts at: the bytes it passed on and those it has
unsigned long long comms_place(const CommsViewCtx *args);

// `count` written in its message: the message `word` where the count is one, else the message `words`
void comms_plural(const CommsViewCtx *args);

#endif
