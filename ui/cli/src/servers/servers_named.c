// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_named.c: the checkers that the reader names, by name or id, stored by their ids. A checker no longer named
// takes its findings with it. The call checks each file that the editor has open again with them, and the tree where
// its check is on. It gives back the names that no checker answers to
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../toolchains/checkers.h"

typedef struct
{
    Keyed *keyed;
    unsigned long long *size;
    const char *id;
    const char *key;
    const char *uri;
    const ServersSink *sink;
} ServersNamedCtx;
