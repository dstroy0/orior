// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_session_requests.h: the calls of debug_session.c that keep no state. Each call reads its values from its
// arguments alone. The state machine is in debug_session.c.
#ifndef DEBUG_DEBUG_SESSION_REQUESTS_H
#define DEBUG_DEBUG_SESSION_REQUESTS_H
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
#include "debug_session_processes.h"
#include "debug_start.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "recording.h"

typedef struct
{
    unsigned long long id;
    CliDebugSession **session_pointer;
    VerbaLinea *err_msg;
    CliDebugSession *session;
    const char *command;
    CliDebugAnswer *answer;
    const Json *json;
    unsigned int node;
    const char *name;
    const char *fallback;
    VerbaLinea *out;
    unsigned long long fallback_u64;
    DebugPathWritten named;
    const void *context;
    const char *path;
    unsigned int one;
} DebugRequestsCtx;

// a string member of a node written as JSON, `fallback` where it is none, or null where `fallback` is EMBED_NULL
void debug_session_requests_text(const DebugRequestsCtx *args);

// a signed member of a node written, 0 where it is none
void debug_session_requests_sign(const DebugRequestsCtx *args);

// a line counted from 1 written counted from 0, `fallback` where it is none, its low 32 bits retained as the window's
void debug_session_requests_line(const DebugRequestsCtx *args);

// a path written by `named`, or as it came where the caller gives none
void debug_session_requests_path(const DebugRequestsCtx *args);

// a variable that an adapter wrote, its name `name` where the caller gives that
void debug_session_requests_variable(const DebugRequestsCtx *args);

// the stack frame at node `frame` of an adapter's answer written as the window reads it, `{"id", "name", "path",
// "line", "col", "ip"}`, its line and column counted from 0 and its path written by `named` (debug_session.c)
void cli_debug_frame_write(const CliDebugOutCtx *args);

// the `bytes` from base64, `size` of them, into `out`, sized for `capacity`. Returns their count (debug_session.c)
unsigned long long cli_debug_base64(const CliDebugTextCtx *args);

// the arguments that set the steps for a session in `language`, put in the object `arguments` of `to` as the object
// `stepping` of `json` gives them (debug_session.c)
void cli_debug_step_arguments(const CliDebugJsonLanguageCtx *args);

// the breakpoints of the array `breakpoints` of `json`, written as the protocol writes them (debug_session.c)
void cli_debug_breakpoints_write(const CliDebugSessionCtx *args);

#endif
