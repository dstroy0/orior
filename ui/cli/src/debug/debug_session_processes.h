// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_session_processes.h: the calls of debug_session.c that keep no state. Each call reads its values from its
// arguments alone. The state machine is in debug_session.c.
#ifndef DEBUG_DEBUG_SESSION_PROCESSES_H
#define DEBUG_DEBUG_SESSION_PROCESSES_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/debug/debug.h"
#include "../../../../includes/develop/executables/executables.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../builds/compile_db.h"
#include "../tests/cargo_tests.h"
#include "../tests/test_runs.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "debug_internal.h"
#include "debug_session_launch.h"
#include "debug_start.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "recording.h"

// A session that a start lists: its place and what it is
typedef struct
{
    CliDebugSession *place;
    const CliDebugInfo *info;
} CliDebugListing;

// The start of the clear of a step across: the session, and whether a clear starts
typedef struct
{
    CliDebugSession *session;
    int clears;
} CliDebugClearing;

typedef struct
{
    const RunResult *run_result;
    VerbaLinea *err_msg;
    const Json *json;
    unsigned int one;
    VerbaLinea *out;
} DebugBytecodeCtx;

// A process listed: its number, and where its name and its line start in the text
typedef struct
{
    unsigned int pid;
    unsigned long long name;
    unsigned long long command;
} CliDebugProcess;

// One listing: the processes in a cell of `capacity`, and their names and lines in a text cell of `text_capacity`. Also
// this process's number, and the capacity that the call sorts the processes through
typedef struct
{
    CliDebugProcess *process;
    unsigned int count;
    unsigned int capacity;
    char *text;
    unsigned long long used;
    unsigned long long text_capacity;
    unsigned int own;
    CliDebugProcess *sorted;
} CliDebugProcessListing;

// the max processes listed, and the max bytes their names and lines take
#define CLI_DEBUG_PROCESSES 16384u

typedef struct
{
    CliDebugProcessListing *listing;
    const char *text;
    const CliDebugProcess *one;
    const CliDebugProcess *other;
    unsigned int from;
    unsigned int to;
} DebugProcessesCtx;

// The two sessions of a step across: the Python session and the native one under it
typedef struct
{
    CliDebugSession *python;
    CliDebugSession *native;
} CliDebugAcross;

typedef struct
{
    CliDebugSession *session;
    const char *data;
    VerbaLinea *err_msg;
    const char *text;
    unsigned long long size;
    unsigned int *number;
} DebugWatchCtx;

// the session put in its place and listed, as a job of the sessions
void debug_session_listed_job(void *context);

// The start of the clear of a step across, as a job of the sessions: 1 where a clear starts, its use taken
void debug_session_across_clearing_job(void *context);

// the last line of what the shim wrote to its errors, with the whole trimmed first, into `err_msg`. Where it wrote
// none, a note that the call could not read the bytecode
void debug_session_bytecode_fail(const DebugBytecodeCtx *args);

// an instruction the shim wrote, written as the window reads one
void debug_session_bytecode_instruction(const DebugBytecodeCtx *args);

void debug_session_processes_list(const EachPidNameCommandCfg *args);

// the processes from `from` to `to` sorted, by halves merged through the sorting capacity
void debug_session_processes_sort(const DebugProcessesCtx *args);

// both sessions marked with the step across of the native one, which their next stop ends, as a job of the sessions
void debug_session_step_across_marked_job(void *context);

// the watchpoint's number lldb names in what it answers, "Watchpoint created: Watchpoint 1: addr = ...", into
// `number`: 1, or 0 where it names none
int debug_session_watch_number(const DebugWatchCtx *args);

#endif
