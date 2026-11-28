// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_act.c: a quick fix or a refactor carried out. The edits of orior's own go back to the caller for a write. For
// a server's action, the server first fills in its edits where it left them out, and they go back for a write. Then its
// command runs, and the server asks for that command's edits on its own. A plugin server carries out its own action,
// and passes to its plugin a command that it does not run itself. This file does not run a fix that runs a line in the
// terminal.
#include "../command_line/pool.h"
#include "servers_internal.h"

typedef struct
{
    const CliJson *json;
    unsigned int edit;
    const char *name;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const char *tree;
    const char *path;
    unsigned int edits;
    CliLsp *server;
    const char *plugin;
    unsigned int command;
    unsigned int action;
    const char *raw;
    unsigned long long size;
    unsigned int wrapped;
} ServersActCtx;
