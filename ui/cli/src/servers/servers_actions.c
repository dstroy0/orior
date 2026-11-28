// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_actions.c: the quick fixes and refactorings for a span of a file. First come the checkers' fixes of the
// findings that touch it. Then come what its server offers, and what each plugin server that has it open offers. Each
// gets the diagnostics that it gave that touch it. A fix offered for a diagnostic and again for its note shows once.
// The fixes that can run come first, and the preferred fixes before the rest.
//
// An action of a plugin's server carries the plugin's id. Thus that server carries it out (servers_act.c). A server
// that gets the file as a slice gets the ask about the slice's lines, with the diagnostics on them.
#include "../command_line/pool.h"
#include "servers_internal.h"

typedef struct
{
    CliKeyed *keyed;
    const char *key;
    unsigned int array;
    CliTextPosition from;
    CliTextPosition to;
    int *written;
    VerbaLinea *out;
    unsigned int all;
    const char *path;
    const char *uri;
    VerbaLinea *params;
    const CliJson *json;
    unsigned int one;
    const char *plugin;
    CliLsp *server;
    VerbaLinea *err_msg;
} ServersActionsCtx;
