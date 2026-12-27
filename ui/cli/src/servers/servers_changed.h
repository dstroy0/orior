// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_changed.h: the calls of servers_start.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in servers_start.c.
#ifndef SERVERS_SERVERS_CHANGED_H
#define SERVERS_SERVERS_CHANGED_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/container/container.h"
#include "../../../../includes/develop/servers/lsp.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/overseer.h"
#include "../../../../includes/program/machine/settings.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/keyed.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../builds/builds.h"
#include "../builds/compile_db.h"
#include "../code/python_paths.h"
#include "../code/schema.h"
#include "../machine/trust.h"
#include "../toolchains/checkers.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"
#include "embed_types.h"

// the toolchain of a file no server of the round serves
#define CLI_SERVERS_CHANGED_NONE 0xffffffffu

// The round, a record of the call that makes it, with each part in a cell of its size given back as the round ends. The
// parts are the tree's files one after another, each with a 0 at its end, and a place for each. Also the files to check
// again, and each changed file's toolchain. Last, the toolchains of the round, the language each serves, and how many
// there are and may be. Last, the spec that a look for a toolchain reads into
typedef struct
{
    char *tree_paths;
    const char **tree;
    unsigned int trees;
    const char **again;
    unsigned int agains;
    unsigned int *file_tool;
    char (*tool)[NAME_MAX_LEN];
    char (*tool_language)[NAME_MAX_LEN];
    unsigned int tools;
    unsigned int tools_max;
    ServerSpec spec;
} CliServersChanged;

typedef struct
{
    const char *file;
    const char **from;
    unsigned long long *size_pointer;
    const char *line;
    unsigned long long length;
    const char *stem;
    unsigned long long size;
    const char *text;
    unsigned int tool;
    const char *const *files;
    unsigned int count;
    const char *path;
    const char *events;
    const char *uri;
    const ServersSink *sink;
    const char *root;
    CliServersChanged *batch;
} ServersChangedCtx;

// the toolchain whose server serves the language `file` opens as: its place among the round's, or
// CLI_SERVERS_CHANGED_NONE where none does
unsigned int servers_changed_tool_get(const ServersChangedCtx *args);

// the stem of the file `file`: its name without its last extension, into `from` and `size`: 1, or 0 where it has none
int servers_changed_stem(const ServersChangedCtx *args);

// whether a line that includes, imports or uses another names `size` bytes of `stem` as a word (servers_start.c)
int servers_line_names(const ServersSizeLengthCtx *args);

// the file of the URI `uri`, gone, reported to have no diagnostics
void servers_changed_removed_emit(const ServersChangedCtx *args);

// the round's cells given back, and the round cleared
void servers_changed_released(CliServersChanged *batch);

// the tree's files under `root` listed and the round's parts taken for `count` files changed: 1, or 0 where the cells
// cannot meet them
int servers_changed_alloc(const ServersChangedCtx *args);

#endif
