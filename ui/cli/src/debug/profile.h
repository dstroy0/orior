// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// profile.h: a profiler for a Python program, on this machine or on another one reached by `ssh`.
//
// The program runs under a shim that looks at every thread's stack every EVERY seconds, and counts each stack that it
// sees. At each look it reads the process's own memory: its private bytes on Windows, and its resident pages elsewhere.
// It puts the growth since the look before to the frames that the program's main thread presents at both looks. Where
// it has no main thread, the first of its threads. The frames go outermost first, as far as the two looks agree. The
// program runs at its own speed under it, where a trace of each allocation would slow it many times over.
//
// Memory taken and kept within one look goes to the frames around it. Every SEND seconds, and once the program ends,
// the shim writes the counts so far on a line of its own. That line starts with MARK, among the program's own lines. On
// another machine the shim goes to its Python on its input, and the lines come back on `ssh`'s output.
//
// A frame of a stack is the function's name, its file, and the line that it starts at. The file is a path under the
// folder that the program ran in, where it is under it. A stack is its frames, the outermost first, each on a line of
// its own (cli_profile.c, profile_shim.c)
#ifndef PROFILE_H
#define PROFILE_H
#include "../tests/test_runs.h"
#include "embed_dispatch_layout.h"

typedef struct CliProfileCfg CliProfileCfg;

// the shim the program runs under (profile_shim.c)
extern const char g_cli_profile_shim[];

// the Python file at `file`, a path under `root`, profiled. That is on this machine, or on the machine that `remote`
// names as `user@host:folder`, in that folder, by the same path. The call first stops any running profile. What it
// reports as it goes comes by `sink`, written as JSON. That is `{"type": "output", "text", "error"}` for a line that
// the program wrote, `{"type": "counts", "counts"}` for the counts so far, and `{"type": "done", "code", "message"}` at
// its end. 1, or 0 with why given (cli_profile.c)
int cli_profile_start(const CliProfileCfg *args);
// the running profile stopped, where one is
void cli_profile_stop(void);

struct CliProfileCfg
{
    const char *root;
    const char *file;
    const char *remote;
    CliJsonSink sink;
    VerbaLinea *err_msg;
};

typedef struct
{
    int (*start)(const CliProfileCfg *args);
} CliProfileNs;
EMBED_TABLE_LAYOUT(CliProfileNs, start);
EMBED_TABLE_STORAGE CliProfileNs cli_profile EMBED_UNUSED = {
    .start = cli_profile_start,
};

#endif
