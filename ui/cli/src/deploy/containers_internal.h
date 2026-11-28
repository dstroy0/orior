// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// containers_internal.h: what the containers sources share: docker run, and why it failed where it did
#ifndef CONTAINERS_INTERNAL_H
#define CONTAINERS_INTERNAL_H
#include "containers.h"
#include "embed_dispatch_layout.h"

typedef struct CliContainersVariableCtx CliContainersVariableCtx;

// docker run with `args`, what it wrote into `run_result`. 1, or 0 with what it printed where it failed, its first line
// where it printed many
int cli_containers_tool(const CliContainersVariableCtx *args);

struct CliContainersVariableCtx
{
    const char *variable;
    const char *program;
    const char *const *request;
    unsigned int count;
    CliRunResult *run_result;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*tool)(const CliContainersVariableCtx *args);
} CliContainersVariableNs;
EMBED_TABLE_LAYOUT(CliContainersVariableNs, tool);
EMBED_TABLE_STORAGE CliContainersVariableNs cli_containers_variable_internal EMBED_UNUSED = {
    .tool = cli_containers_tool,
};

#endif
