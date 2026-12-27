// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// cli_comms_command.h: the commands of tabvla for the comms layer, which keep no state. Each call reads its values from
// its arguments alone. The state of the layer is in includes/network/comms/comms.c.
#ifndef COMMS_CLI_COMMS_COMMAND_H
#define COMMS_CLI_COMMS_COMMAND_H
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

// A step of the Comms pane: the tree open, the millisecond of the step, and 1 where the pane shows. `force` lists the
// channels again where the layer did not move
typedef struct
{
    const char *root;
    unsigned long long now_ms;
    int displayed;
    int force;
} CliCommsStepCfg;

// The step of the Channels view, and the step of the Requests view, which takes the end of a send at any time. 1 where
// either changed what the pane draws (cli_comms_command.c)
int cli_comms_step(const CliCommsStepCfg *args);

#endif
