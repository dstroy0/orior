// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// protocol.h: the query's face on the command line. That is the programs that the query needs, found through the
// toolchains. Also every command of the query as a job of the Protocol menu (catalog.h), and the words of
// `imp protocol`, run by the query.
//
// Nothing here stores a list of languages or parts. Each is the files of the bridge's folder that name it. A language
// has its map to the bridge, .klm, and its ruleset, .krs. A part has its machine file, .khw, its record, .kqr, and its
// costs, .ksc. The query reads them the same way (query_jobs.c)
#ifndef PROTOCOL_H
#define PROTOCOL_H
#include "../../../../includes/program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"

typedef struct CliProtocolCfg CliProtocolCfg;

// the programs as the toolchains find them: the compilers of the gcc or the llvm toolchain, whichever the reader chose.
// Also the cuda toolchain's nvcc and the programs beside it, the msvc toolchain's cl, and the python toolchain's
// program. Where the reader chose no toolchain, the PATH alone. The call reports a program that it did not find as the
// toolchains report it. That is the tool's name, and that File, Toolchains opens its install page or takes its folder
QueryPrograms cli_protocol_programs(void);

// `imp protocol <words>`, `count` of them, run on the tree at `root`, with each line printed through `sink`. The code
// to exit with, or -1 with why the call could not run the words, printed through `sink`
int cli_protocol_run(const CliProtocolCfg *args);

struct CliProtocolCfg
{
    const char *root;
    const char *const *words;
    unsigned int count;
    QuerySink sink;
};

typedef struct
{
    int (*run)(const CliProtocolCfg *args);
} CliProtocolNs;
EMBED_TABLE_LAYOUT(CliProtocolNs, run);
EMBED_TABLE_STORAGE CliProtocolNs cli_protocol EMBED_UNUSED = {
    .run = cli_protocol_run,
};

#endif
