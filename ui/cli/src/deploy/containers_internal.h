// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// containers_internal.h: what the containers sources share: docker and kubectl run
#ifndef CONTAINERS_INTERNAL_H
#define CONTAINERS_INTERNAL_H
#include "../../../../includes/text/json_tree/json_tree.h"
#include "containers.h"
#include "embed_dispatch_layout.h"

typedef struct CliContainersOutCtx CliContainersOutCtx;
typedef struct CliContainersVariableCtx CliContainersVariableCtx;
typedef struct CliContainersOutListingCtx CliContainersOutListingCtx;
typedef struct CliContainersCtx CliContainersCtx;

// docker or kubectl run with `args`, what it wrote into `run_result`: 1, or 0 with what it printed where it failed, its
// first line where it printed many
int cli_containers_tool(const CliContainersVariableCtx *args);
struct CliContainersOutCtx
{
    VerbaLinea *out;
    int list_entries;
    const char *problem;
    const char *text;
    unsigned long long size;
    unsigned long long problem_size;
};

struct CliContainersVariableCtx
{
    const char *variable;
    const char *program;
    const char *const *request;
    unsigned int count;
    RunResult *run_result;
    VerbaLinea *err_msg;
};

struct CliContainersOutListingCtx
{
    VerbaLinea *out;
    int list_entries;
    const char *problem;
    unsigned long long length;
};

struct CliContainersCtx
{
    VerbaLinea *out;
    unsigned int max;
    unsigned long long text_max;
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
