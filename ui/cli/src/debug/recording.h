// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// recording.h: a Python program's run recorded as it goes, and a debug adapter that steps through the record backward
// as well as forward. The adapter runs in impero itself.
//
// The recorder is a shim that the program runs under. It notes each line of the tree's own code that the program runs,
// before the line runs. With each line go the names of the line's frame whose values changed since the frame's last
// line, each value as `reprlib` writes it. Also each call and return of the tree's functions, and each exception
// raised. A step of the record is one such line. The values that a stop shows are the frame's as that line was about to
// run.
//
// The adapter answers the requests that a debugger's client sends. Continue and Reverse go to the next or the last
// step at a breakpoint, or at an exception raised where those stop it. Step Over, Into and Out go forward as a live
// debugger's do. Step Back goes to the frame's line before, past the calls that it made. Two requests of orior's own
// read a name's values through the run, each where it changed and the line that changed it. They also go to any step
// (recording_read.c, recording_replay.c, recording_answer.c, recording_serve.c, recording_request.c, recording_shim.c)
#ifndef RECORDING_H
#define RECORDING_H
#include "../../../../includes/debug/dap.h"
#include "embed_dispatch_layout.h"

typedef struct CliRecordingCfg CliRecordingCfg;

// the adapter begun that records a Python program's run in the tree at `root` and steps through it. Its context, for
// cli_dap_within to hand `cli_recording_serve`, or NULL where no capacity for the replay remains (recording_request.c)
void *cli_recording_begin(const CliRecordingCfg *args);
// a request served
int cli_recording_serve(const CliDapServeCfg *args);

struct CliRecordingCfg
{
    const char *root;
};

typedef struct
{
    void *(*begin)(const CliRecordingCfg *args);
} CliRecordingNs;
EMBED_TABLE_LAYOUT(CliRecordingNs, begin);
EMBED_TABLE_STORAGE CliRecordingNs cli_recording EMBED_UNUSED = {
    .begin = cli_recording_begin,
};

typedef struct
{
    int (*serve)(const CliDapServeCfg *args);
} CliDapServeNs;
EMBED_TABLE_LAYOUT(CliDapServeNs, serve);
EMBED_TABLE_STORAGE CliDapServeNs cli_dap_serve EMBED_UNUSED = {
    .serve = cli_recording_serve,
};

#endif
