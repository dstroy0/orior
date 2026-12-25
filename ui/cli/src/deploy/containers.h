// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// containers.h: the machine's Docker containers, through docker: a container started, stopped or restarted, its logs
// read, and a command run in it. ORIOR_DOCKER names another program, with words of its own before docker's
// (cli_containers.c)
#ifndef CONTAINERS_H
#define CONTAINERS_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliContainersOutCfg CliContainersOutCfg;
typedef struct CliContainersOutLineCfg CliContainersOutLineCfg;
typedef struct CliContainersCfg CliContainersCfg;

// how many lines of a container's log the call reads, its last
#define CLI_LOG_LINES 500u

// the container `name` started, stopped or restarted, as `act` specifies. 1, or 0 with why given
int cli_containers_act(const CliContainersCfg *args);
// the last CLI_LOG_LINES lines that the container `name` wrote, its output and its errors as they came, written as a
// JSON string. 1, or 0 with why given
int cli_containers_logs(const CliContainersOutLineCfg *args);
// `line` run in the container `name` by its shell. What it wrote goes as a JSON string, with its errors after, and its
// exit code where it is not 0. 1, or 0 with why given
int cli_containers_run_in(const CliContainersOutLineCfg *args);

struct CliContainersOutCfg
{
    VerbaLinea *out;
    const char *name;
    VerbaLinea *err_msg;
    const char *space;
    const char *container;
};

struct CliContainersOutLineCfg
{
    VerbaLinea *out;
    const char *name;
    VerbaLinea *err_msg;
    const char *line;
};

struct CliContainersCfg
{
    const char *name;
    const char *act;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*logs)(const CliContainersOutLineCfg *args);
    int (*run_in)(const CliContainersOutLineCfg *args);
} CliContainersOutLineNs;
EMBED_TABLE_LAYOUT(CliContainersOutLineNs, logs, run_in);
EMBED_TABLE_STORAGE CliContainersOutLineNs cli_containers_out_line EMBED_UNUSED = {
    .logs = cli_containers_logs,
    .run_in = cli_containers_run_in,
};

typedef struct
{
    int (*act)(const CliContainersCfg *args);
} CliContainersNs;
EMBED_TABLE_LAYOUT(CliContainersNs, act);
EMBED_TABLE_STORAGE CliContainersNs cli_containers EMBED_UNUSED = {
    .act = cli_containers_act,
};

#endif
