// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// host.h: impero in a Flatpak's sandbox runs the machine's own programs on the machine. It does so through a stand-in
// of each program's name, put first on the PATH (host.c)
#ifndef HOST_H
#define HOST_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliHostIntoCfg CliHostIntoCfg;
typedef struct CliHostCfg CliHostCfg;

// whether impero runs inside a Flatpak's sandbox
int cli_sandbox(void);
// the stand-in for the machine's program `name`, written into `line`
void cli_are_in(const CliHostCfg *args);
// a stand-in written in `into` for each program of `names`, one a line, but those that stay running inside: how many,
// or -1 with why given
long long cli_are_ins_write(const CliHostIntoCfg *args);
// inside a sandbox, a stand-in made for each program on the machine's PATH, with their folder put first on orior's own
// PATH. All that orior starts take that PATH. The call returns how many it made, -1 with why, or -2 outside a sandbox.
// Run it as impero starts, before it starts anything else
long long cli_host_prepare(const CliHostIntoCfg *args);

struct CliHostIntoCfg
{
    const char *into;
    const char *names;
    VerbaLinea *err_msg;
};

struct CliHostCfg
{
    const char *name;
    VerbaLinea *line;
};

typedef struct
{
    void (*are_in)(const CliHostCfg *args);
} CliHostNs;
EMBED_TABLE_LAYOUT(CliHostNs, are_in);
EMBED_TABLE_STORAGE CliHostNs cli_host EMBED_UNUSED = {
    .are_in = cli_are_in,
};

typedef struct
{
    long long (*are_ins_write)(const CliHostIntoCfg *args);
    long long (*prepare)(const CliHostIntoCfg *args);
} CliHostIntoNs;
EMBED_TABLE_LAYOUT(CliHostIntoNs, are_ins_write, prepare);
EMBED_TABLE_STORAGE CliHostIntoNs cli_host_into EMBED_UNUSED = {
    .are_ins_write = cli_are_ins_write,
    .prepare = cli_host_prepare,
};

#endif
