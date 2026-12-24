// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_session.c: the sessions in their places. That is a session taken for a request and let go. Also a place freed
// once its session is off the list, its adapter ended, and no request uses it. Then the requests sent to an adapter in
// work states of their own, and the sessions listed. Last, a file's breakpoints set in each session that debugs it, and
// sessions ended
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/command_line/command_line_base.h"
#include "../../../../includes/command_line/command_line_base_calls.h"
#include "../../../../includes/debug/debug.h"
#include "../../../../includes/executables/executables.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "../builds/compile_db.h"
#include "../tests/cargo_tests.h"
#include "../tests/test_runs.h"
#include "debug_internal.h"
#include "debug_start.h"
#include "recording.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"

// `run` with `context` run as one job of the sessions, after the jobs pushed before it, and returned from as it
// ends. A job that runs a job of the sessions runs it at once (debug_session.c)
static void cli_debug_run(void (*run)(void *context), void *context);

// a request's work state, taken with its arguments empty for writes into `answer`. The call waits while every one is in
// use (debug_session.c)
static CliDebugAnswer *cli_debug_answer_alloc(void);
// the command `command` sent to the session taken with those arguments, an empty object where the caller wrote none.
// The call waits up to `wait` milliseconds for the answer and reads it. 1, or 0 with why given (debug_session.c)
static int cli_debug_request(const CliDebugSessionCommandCtx *args);
// the work state given back (debug_session.c)
static void cli_debug_answer_free(const CliDebugSessionCommandCtx *args);

// session `id` listed, taken for a request, with its adapter referenced. Returns NULL with `"that session has ended"`
// given where the sessions do not list it (debug_session.c)
static CliDebugSession *cli_debug_alloc(const CliDebugErrMsgIdCtx *args);
// a session taken, let go, and its adapter given back. Where that was the last use of a session that the sessions no
// longer list, and whose adapter ended, the code frees its place (debug_session.c)
static void cli_debug_let_go(const CliDebugSessionErrMsgCtx *args);
// a free place taken for a session, NULL where every one is in use (debug_session.c)
static CliDebugSession *cli_debug_position(void);
// a session's two lists' cells released and the lists empty
static void cli_debug_lists_released(const CliDebugSessionErrMsgCtx *args);
// the code writes what a session is, as the window reads it (debug_session.c)
static void cli_debug_info_write(const CliDebugInfoCtx *args);
// the native session debugging the same process as Python session `id`, taken, NULL where there is none
static CliDebugSession *cli_debug_native_get(const CliDebugErrMsgIdCtx *args);

// the breakpoints of `file` of the array `breakpoints` of `json`, set through a session taken. The code keeps the
// number of each placed one, and writes each line and whether it is bound into `out` as pairs. 1, or 0 with why given
// (debug_session.c)
static int cli_debug_set(const CliDebugSessionCtx *args);

// whether a session in `language` debugs the file at `file` (debug_session.c)
static int cli_debug_allocs(const CliDebugFileCtx *args);
// the `bytes` from base64, `size` of them, into `out`, sized for `capacity`. Returns their count (debug_session.c)
static unsigned long long cli_debug_base64(const CliDebugTextCtx *args);
// the node `from` of `json` made in `to`, with each "{name}" in its strings filled in from `names` and `withs`, `count`
// of them. Where `numbered`, each string of digits alone becomes a number (debug_session.c)
static unsigned int cli_debug_fill(const CliDebugJsonCtx *args);
// the arguments that set the steps for a session in `language`, put in the object `arguments` of `to` as the object
// `stepping` of `json` gives them (debug_session.c)
static void cli_debug_step_arguments(const CliDebugJsonLanguageCtx *args);
// the breakpoints of the array `breakpoints` of `json`, written as the protocol writes them (debug_session.c)
static void cli_debug_breakpoints_write(const CliDebugSessionCtx *args);
// the stack frame at node `frame` of an adapter's answer written as the window reads it, `{"id", "name", "path",
// "line", "col", "ip"}`, its line and column counted from 0 and its path written by `named` (debug_session.c)
static void cli_debug_frame_write(const CliDebugOutCtx *args);

// the adapter for `language` that the code finds, with the toolchain that `ahead` names tried first. Its spec goes into
// `json` from the manifest. Its node goes into `spec`, the toolchain's name and id each into a place of
// NAME_MAX_LEN, and the program's path into one of PATH_MAX_LEN. A toolchain whose name or id passes its place
// is no candidate. 1, or 0 with why given (debug_session.c)
static int cli_debug_adapter(const CliDebugErrMsgCtx *args);
// the program that a CMake or Meson build makes from `made`, built as that build builds it, into `program`
// (debug_session.c)
static int cli_debug_build_program(const CliDebugErrMsgProgramCtx *args);
// the file at `path` built for debugging where its language needs a build. The toolchain that `ahead` names builds it
// where it can, else the first one found. The program goes into `program`. Returns 1 with `built` set, or 1 with it
// clear for a language that runs from its source. Else 0 with why given (debug_session.c)
static int cli_debug_build(const CliDebugErrMsgLanguageCtx *args);

// an adapter's event received for the session in place `context`. A stop at a breakpoint that the reader did not place,
// in a session whose data breakpoints are lldb's watchpoints, is a data breakpoint's stop. The code reports it as that
// (debug_session.c)
static void cli_debug_event(void *context, const char *event, const char *body, unsigned long long size);
// the `text` run as a command of lldb's own in the session taken, with what it prints into `out`. 1, or 0 with why
// given, and the answer's text reports a command that failed (debug_session.c)
static int cli_debug_lldb_command(const CliDebugSessionErrMsgCtx *args);
// orior's script loaded into lldb in the session taken, once (debug_session.c)
static int cli_debug_lldb_script(const CliDebugSessionErrMsgCtx *args);

typedef struct
{
    int (*request)(const CliDebugSessionCommandCtx *args);
    void (*answer_free)(const CliDebugSessionCommandCtx *args);
} CliDebugSessionCommandNs;
EMBED_TABLE_LAYOUT(CliDebugSessionCommandNs, request, answer_free);
EMBED_TABLE_STORAGE CliDebugSessionCommandNs cli_debug_session_command_internal EMBED_UNUSED = {
    .request = cli_debug_request,
    .answer_free = cli_debug_answer_free,
};

typedef struct
{
    CliDebugSession *(*take)(const CliDebugErrMsgIdCtx *args);
    CliDebugSession *(*native_get)(const CliDebugErrMsgIdCtx *args);
} CliDebugErrMsgIdNs;
EMBED_TABLE_LAYOUT(CliDebugErrMsgIdNs, take, native_get);
EMBED_TABLE_STORAGE CliDebugErrMsgIdNs cli_debug_err_msg_id_internal EMBED_UNUSED = {
    .take = cli_debug_alloc,
    .native_get = cli_debug_native_get,
};

typedef struct
{
    void (*let_go)(const CliDebugSessionErrMsgCtx *args);
    void (*lists_released)(const CliDebugSessionErrMsgCtx *args);
    int (*lldb_command)(const CliDebugSessionErrMsgCtx *args);
    int (*lldb_script)(const CliDebugSessionErrMsgCtx *args);
} CliDebugSessionErrMsgNs;
EMBED_TABLE_LAYOUT(CliDebugSessionErrMsgNs, let_go, lists_released, lldb_command, lldb_script);
EMBED_TABLE_STORAGE CliDebugSessionErrMsgNs cli_debug_session_err_msg_internal EMBED_UNUSED = {
    .let_go = cli_debug_let_go,
    .lists_released = cli_debug_lists_released,
    .lldb_command = cli_debug_lldb_command,
    .lldb_script = cli_debug_lldb_script,
};

typedef struct
{
    void (*info_write)(const CliDebugInfoCtx *args);
} CliDebugInfoNs;
EMBED_TABLE_LAYOUT(CliDebugInfoNs, info_write);
EMBED_TABLE_STORAGE CliDebugInfoNs cli_debug_info_internal EMBED_UNUSED = {
    .info_write = cli_debug_info_write,
};

typedef struct
{
    int (*set)(const CliDebugSessionCtx *args);
    void (*breakpoints_write)(const CliDebugSessionCtx *args);
} CliDebugSessionNs;
EMBED_TABLE_LAYOUT(CliDebugSessionNs, set, breakpoints_write);
EMBED_TABLE_STORAGE CliDebugSessionNs cli_debug_session_internal EMBED_UNUSED = {
    .set = cli_debug_set,
    .breakpoints_write = cli_debug_breakpoints_write,
};

typedef struct
{
    int (*allocs)(const CliDebugFileCtx *args);
} CliDebugFileNs;
EMBED_TABLE_LAYOUT(CliDebugFileNs, allocs);
EMBED_TABLE_STORAGE CliDebugFileNs cli_debug_file_internal EMBED_UNUSED = {
    .allocs = cli_debug_allocs,
};

typedef struct
{
    unsigned long long (*base64)(const CliDebugTextCtx *args);
} CliDebugTextNs;
EMBED_TABLE_LAYOUT(CliDebugTextNs, base64);
EMBED_TABLE_STORAGE CliDebugTextNs cli_debug_text_internal EMBED_UNUSED = {
    .base64 = cli_debug_base64,
};

typedef struct
{
    unsigned int (*fill)(const CliDebugJsonCtx *args);
} CliDebugJsonNsTable;
EMBED_TABLE_LAYOUT(CliDebugJsonNsTable, fill);
EMBED_TABLE_STORAGE CliDebugJsonNsTable cli_debug_json_internal EMBED_UNUSED = {
    .fill = cli_debug_fill,
};

typedef struct
{
    void (*step_arguments)(const CliDebugJsonLanguageCtx *args);
} CliDebugJsonLanguageNs;
EMBED_TABLE_LAYOUT(CliDebugJsonLanguageNs, step_arguments);
EMBED_TABLE_STORAGE CliDebugJsonLanguageNs cli_debug_json_language_internal EMBED_UNUSED = {
    .step_arguments = cli_debug_step_arguments,
};

typedef struct
{
    void (*frame_write)(const CliDebugOutCtx *args);
} CliDebugOutNsTable;
EMBED_TABLE_LAYOUT(CliDebugOutNsTable, frame_write);
EMBED_TABLE_STORAGE CliDebugOutNsTable cli_debug_out_internal EMBED_UNUSED = {
    .frame_write = cli_debug_frame_write,
};

typedef struct
{
    int (*adapter)(const CliDebugErrMsgCtx *args);
} CliDebugErrMsgNs;
EMBED_TABLE_LAYOUT(CliDebugErrMsgNs, adapter);
EMBED_TABLE_STORAGE CliDebugErrMsgNs cli_debug_err_msg_internal EMBED_UNUSED = {
    .adapter = cli_debug_adapter,
};

typedef struct
{
    int (*build_program)(const CliDebugErrMsgProgramCtx *args);
} CliDebugErrMsgProgramNs;
EMBED_TABLE_LAYOUT(CliDebugErrMsgProgramNs, build_program);
EMBED_TABLE_STORAGE CliDebugErrMsgProgramNs cli_debug_err_msg_program_internal EMBED_UNUSED = {
    .build_program = cli_debug_build_program,
};

typedef struct
{
    int (*build)(const CliDebugErrMsgLanguageCtx *args);
} CliDebugErrMsgLanguageNs;
EMBED_TABLE_LAYOUT(CliDebugErrMsgLanguageNs, build);
EMBED_TABLE_STORAGE CliDebugErrMsgLanguageNs cli_debug_err_msg_language_internal EMBED_UNUSED = {
    .build = cli_debug_build,
};

static CliDebugWorkState s_cli_debug = {.wake = WAKE_INIT};

// orior's script in lldb (debug_session.c)
static const char s_cli_debug_lldb_script[] =
    "\n"
    "import os\n"
    "import re\n"
    "\n"
    "import lldb\n"
    "\n"
    "NAME = \"orior_watch\"\n"
    "BRANCHES = (\"b\", \"bl\", \"br\", \"blr\", \"cbz\", \"cbnz\", \"tbz\", \"tbnz\")\n"
    "\n"
    "\n"
    "def changed(frame, watchpoint, internal_dict):\n"
    "    thread = frame.GetThread()\n"
    "    process = thread.GetProcess()\n"
    "    target = process.GetTarget()\n"
    "    pc = frame.GetPC()\n"
    "    found = target.ReadInstructions(lldb.SBAddress(pc, target), 1)\n"
    "    places = [pc]\n"
    "    if found.GetSize():\n"
    "        one = found.GetInstructionAtIndex(0)\n"
    "        name = one.GetMnemonic(target).lower()\n"
    "        after = pc + one.GetByteSize()\n"
    "        operands = one.GetOperands(target).split(\";\")[0].strip()\n"
    "        direct = re.search(r\"(?:^|[\\s,])(0x[0-9a-fA-F]+)$\", operands)\n"
    "        if name.startswith(\"ret\"):\n"
    "            if target.GetTriple().startswith((\"arm\", \"aarch64\")):\n"
    "                back = frame.FindRegister(\"lr\").GetValueAsUnsigned()\n"
    "                places = [back] if back else [after]\n"
    "            else:\n"
    "                error = lldb.SBError()\n"
    "                back = process.ReadPointerFromMemory(frame.GetSP(), error)\n"
    "                places = [back] if error.Success() else [after]\n"
    "        elif name.startswith((\"j\", \"call\", \"loop\", \"b.\")) or name in BRANCHES:\n"
    "            places = [after]\n"
    "            if direct:\n"
    "                to = int(direct.group(1), 16)\n"
    "                places = [to] if name in (\"jmp\", \"b\") else [after, to]\n"
    "        else:\n"
    "            places = [after]\n"
    "    for at in places:\n"
    "        breakpoint = target.BreakpointCreateByAddress(at)\n"
    "        breakpoint.SetOneShot(True)\n"
    "        breakpoint.AddName(NAME)\n"
    "        breakpoint.SetScriptCallbackFunction(\"orior_lldb.reached\")\n"
    "    return False\n"
    "\n"
    "\n"
    "def reached(frame, location, internal_dict):\n"
    "    target = frame.GetThread().GetProcess().GetTarget()\n"
    "    here = location.GetBreakpoint().GetID()\n"
    "    others = [target.GetBreakpointAtIndex(at) for at in range(target.GetNumBreakpoints())]\n"
    "    for one in others:\n"
    "        if one.MatchesName(NAME) and one.GetID() != here:\n"
    "            target.BreakpointDelete(one.GetID())\n"
    "    return True\n"
    "\n"
    "\n"
    "def across(target, root, name):\n"
    "    root = os.path.normcase(os.path.abspath(root))\n"
    "    inside = lambda path: bool(path) and os.path.normcase(os.path.abspath(path)).startswith(root + os.sep)\n"
    "    modules = lldb.SBFileSpecList()\n"
    "    files = lldb.SBFileSpecList()\n"
    "    seen = set()\n"
    "    for module in target.module_iter():\n"
    "        if not inside(module.GetFileSpec().fullpath):\n"
    "            continue\n"
    "        modules.Append(module.GetFileSpec())\n"
    "        for at in range(module.GetNumCompileUnits()):\n"
    "            unit = module.GetCompileUnitAtIndex(at)\n"
    "            specs = [unit.GetFileSpec()] + [unit.GetSupportFileAtIndex(one) for one in "
    "range(unit.GetNumSupportFiles())]\n"
    "            for spec in specs:\n"
    "                path = spec.fullpath\n"
    "                if inside(path) and os.path.isfile(path) and os.path.normcase(path) not in seen:\n"
    "                    seen.add(os.path.normcase(path))\n"
    "                    files.Append(spec)\n"
    "    if not files.GetSize():\n"
    "        return 0\n"
    "    breakpoint = target.BreakpointCreateBySourceRegex(\".\", modules, files)\n"
    "    breakpoint.SetOneShot(True)\n"
    "    breakpoint.AddName(name)\n"
    "    return breakpoint.GetNumLocations()\n";

// The jobs of the sessions, on a claim and job ring of their own
static JobRing s_debug_jobs = JOB_RING_INIT(s_debug_jobs);

static void cli_debug_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_debug_jobs, run, context);
}

// The requests in their places, the stamp of each place's grant, and the wake that each give of a place moves. The
// holder of a place alone reads and writes its request and its stamp
static CliDebugAnswer s_answers[CLI_DEBUG_ANSWERS];
static embed_word s_answer_stamps[CLI_DEBUG_ANSWERS];
static Wake s_answers_wake = WAKE_INIT;

// The places of the requests as a ticket ring of embedded_types, one place for each request, behind its turnstiles.
// Then the next ticket
EMBED_STATIC_ASSERT((CLI_DEBUG_ANSWERS & (CLI_DEBUG_ANSWERS - 1u)) == 0u, "CLI_DEBUG_ANSWERS must be a power of two");
static EmbedTicketRingSlot s_answer_slots[CLI_DEBUG_ANSWERS];
static EmbedTicketRing s_answer_ring = {.mask = CLI_DEBUG_ANSWERS - 1u, .slots = s_answer_slots};
static EmbedTurnstiles s_answer_turnstiles;
static embed_atomic_u32 s_answer_ticket;

typedef struct
{
    CliDebugSession *session;
} DebugSessionCtx;
// a place freed where its session is off the list, its adapter's last event came, and nothing uses it. The caller
// runs in a job of the sessions
EMBED_INLINE void session_freed_where_finish(const DebugSessionCtx *args)
{
    if (args->session->reserved && !args->session->list_entries && args->session->adapter_ended &&
        (args->session->users == 0u))
    {
        EMBED_CALL(cli_debug_session_err_msg_internal.lists_released, CliDebugSessionErrMsgCtx,
                   .session = args->session);
        json_stored_release(&(JsonStoredCfg){.stored = &args->session->start});
        args->session->reserved = 0;
    }
}

static CliDebugSession *cli_debug_alloc_run(const CliDebugErrMsgIdCtx *args)
{
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        CliDebugSession *const session = &s_cli_debug.sessions[at];
        if (session->reserved && session->list_entries && (session->info.id == args->id))
        {
            session->users += 1u;
            EMBED_CALL(debug_dap.ref, DapCfg, .dap = session->dap);
            return session;
        }
    }
    mmgr_line_put(args->err_msg, command_line_message("debug-session.session-ended"));
    return NULL;
}

// One call of cli_debug_alloc as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    const CliDebugErrMsgIdCtx *args;
    CliDebugSession *result;
} CliSessionsJobDebugAlloc;

// the job of cli_debug_alloc, run by the thread that holds the claim of the sessions
static void cli_debug_alloc_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobDebugAlloc *const call = (CliSessionsJobDebugAlloc *)context;
    call->result = cli_debug_alloc_run(call->args);
}

static CliDebugSession *cli_debug_alloc(const CliDebugErrMsgIdCtx *args)
{
    CliSessionsJobDebugAlloc call = {args, NULL};
    cli_debug_run(cli_debug_alloc_job, &call);
    return call.result;
}

// the use of the session `context` given back, and its place freed where nothing else holds it, as a job of the
// sessions
static void debug_let_go_job(void *context)
{
    // Explicit cast reads the context as the session that the use is of
    CliDebugSession *const session = (CliDebugSession *)context;
    session->users -= 1u;
    EMBED_CALL(session_freed_where_finish, DebugSessionCtx, .session = session);
}

static void cli_debug_let_go(const CliDebugSessionErrMsgCtx *args)
{
    // the adapter's reference goes before the job, since its last reference waits on the adapter's reader
    EMBED_CALL(debug_dap.unref, DapCfg, .dap = args->session->dap);
    cli_debug_run(debug_let_go_job, args->session);
}

static void cli_debug_lists_released(const CliDebugSessionErrMsgCtx *args)
{
    CliDebugSession *const session = args->session;
    if (session->positioned_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(session->positioned_cell, g_debug_owner);
    }
    if (session->data_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(session->data_cell, g_debug_owner);
    }
    session->positioned_cell = NULL;
    session->positioned_count = 0u;
    session->positioned_capacity = 0u;
    session->data_cell = NULL;
    session->data_count = 0u;
    session->data_capacity = 0u;
}

static CliDebugSession *cli_debug_position_run(void)
{
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        CliDebugSession *const session = &s_cli_debug.sessions[at];
        if (!session->reserved)
        {
            session->reserved = 1;
            session->list_entries = 0;
            session->adapter_ended = 0;
            session->users = 1u;
            session->dap = NULL;
            // the two lists in movable cells at their max, both or neither
            session->positioned_cell = g_platform_guard->movable_buf_alloc(
                (unsigned long long)CLI_DEBUG_POSITIONED * sizeof(long long), g_debug_owner);
            session->data_cell = (session->positioned_cell != NULL)
                                     ? g_platform_guard->movable_buf_alloc(
                                           (unsigned long long)CLI_DEBUG_DATA * NAME_MAX_LEN, g_debug_owner)
                                     : NULL;
            session->positioned_count = 0u;
            session->positioned_capacity = 0u;
            session->data_count = 0u;
            session->data_capacity = 0u;
            if (session->data_cell != NULL)
            {
                session->positioned_capacity = CLI_DEBUG_POSITIONED;
                session->data_capacity = CLI_DEBUG_DATA;
            }
            else
            {
                EMBED_CALL(cli_debug_session_err_msg_internal.lists_released, CliDebugSessionErrMsgCtx,
                           .session = session);
            }
            EMBED_ATOMIC_STORE(&session->watching, 0u);
            EMBED_ATOMIC_STORE(&session->scripted, 0u);
            session->has_across = 0;
            EMBED_ATOMIC_STORE(&session->pid, 0ULL);
            EMBED_ATOMIC_STORE(&session->initialized, 0u);
            memor.set(&(MemoriaCfg){.dst = &session->info, .val = 0, .bytes = sizeof(session->info)});
            return session;
        }
    }
    return NULL;
}

// One call of cli_debug_position as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    CliDebugSession *result;
} CliSessionsJobDebugPosition;

// the job of cli_debug_position, run by the thread that holds the claim of the sessions
static void cli_debug_position_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobDebugPosition *const call = (CliSessionsJobDebugPosition *)context;
    call->result = cli_debug_position_run();
}

static CliDebugSession *cli_debug_position(void)
{
    CliSessionsJobDebugPosition call = {NULL};
    cli_debug_run(cli_debug_position_job, &call);
    return call.result;
}

static CliDebugSession *cli_debug_native_get_run(const CliDebugErrMsgIdCtx *args)
{
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        CliDebugSession *const session = &s_cli_debug.sessions[at];
        if (session->reserved && session->list_entries && session->info.has_parent &&
            (session->info.parent == args->id) &&
            (!cellul.eq(&(CatenaFinitaCfg){.src = session->info.language, .other = "python", .cap = POOL_BYTES})) &&
            session->info.has_process)
        {
            session->users += 1u;
            EMBED_CALL(debug_dap.ref, DapCfg, .dap = session->dap);
            return session;
        }
    }
    return NULL;
}

// One call of cli_debug_native_get as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    const CliDebugErrMsgIdCtx *args;
    CliDebugSession *result;
} CliSessionsJobDebugNativeGet;

// the job of cli_debug_native_get, run by the thread that holds the claim of the sessions
static void cli_debug_native_get_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobDebugNativeGet *const call = (CliSessionsJobDebugNativeGet *)context;
    call->result = cli_debug_native_get_run(call->args);
}

static CliDebugSession *cli_debug_native_get(const CliDebugErrMsgIdCtx *args)
{
    CliSessionsJobDebugNativeGet call = {args, NULL};
    cli_debug_run(cli_debug_native_get_job, &call);
    return call.result;
}

static CliDebugAnswer *cli_debug_answer_alloc(void)
{
    CliDebugAnswer *answer = NULL;
    while (answer == NULL)
    {
        const unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_answers_wake);
        embed_word stamp = 0u;
        const unsigned int place = ticket_place_taken(&s_answer_ring, &s_answer_turnstiles, &s_answer_ticket,
                                                      (unsigned char *)s_answers, sizeof(s_answers[0]), &stamp);
        answer = (place < CLI_DEBUG_ANSWERS) ? &s_answers[place] : NULL;
        if (answer != NULL)
        {
            s_answer_stamps[place] = stamp;
        }
        if (answer == NULL)
        {
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_answers_wake, .seen = wake_seen);
        }
    }
    platform_text_begun(&answer->args, CLI_DEBUG_ARGS, platform_place_g_debug_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &answer->json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    answer->root = JSON_NONE;
    return answer;
}

static void cli_debug_answer_free(const CliDebugSessionCommandCtx *args)
{
    platform_text_ended(&args->answer->args);
    g_platform_guard->buf_release(args->answer->json.node,
                                  mmgr_owner_of_buf(platform_pool_series(), args->answer->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&args->answer->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    // the request lies in the table of the places, at or past its start
    ticket_place_given(&s_answer_ring, &s_answer_turnstiles, s_answer_stamps[args->answer - s_answers]);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_answers_wake);
}

static int cli_debug_request(const CliDebugSessionCommandCtx *args)
{
    const char *command = args->command;
    CliDebugAnswer *answer = args->answer;
    unsigned long long wait = args->wait;
    VerbaLinea *err_msg = args->err_msg;
    if (!mmgr_line_ok(&answer->args.line))
    {
        mmgr_line_put(err_msg, command_line_message("debug-session.arguments-request-too-large"));
        return 0;
    }
    // the arguments as written, an empty object where none are; and the work state emptied for a request after this one
    const unsigned long long written = platform_text_size(&answer->args);
    g_platform_guard->buf_release(answer->json.node, mmgr_owner_of_buf(platform_pool_series(), answer->json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&answer->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    LspAnswer reply;
    const int answered =
        EMBED_CALL(dap_err_msg.request, DapErrMsgCfg, .dap = args->session->dap, .command = command,
                   .arguments = (written > 0ULL) ? answer->args.cell : "{}",
                   .length = (written > 0ULL) ? written : 2ULL, .wait = wait, .answer = &reply, .err_msg = err_msg);
    platform_text_reset(&answer->args);
    if (!answered)
    {
        return 0;
    }
    answer->root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &answer->json,
                              .text = reply.text, .size = reply.size, .nodes_more = 0u, .text_more = 0ULL,
                              .err_msg = err_msg, .owner = g_debug_owner);
    g_platform_guard->buf_release(reply.message, g_debug_owner);
    return answer->root != JSON_NONE;
}

static void cli_debug_info_write(const CliDebugInfoCtx *args)
{
    mmgr_line_put(args->out, "{\"id\":");
    mmgr_line_decimal(args->out, args->info->id, 1u);
    mmgr_line_put(args->out, ",\"name\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)args->info->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->info->name, .cap = POOL_BYTES}));
    mmgr_line_put(args->out, ",\"tool\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)args->info->tool,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->info->tool, .cap = POOL_BYTES}));
    mmgr_line_put(args->out, ",\"language\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)args->info->language,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->info->language, .cap = POOL_BYTES}));
    mmgr_line_put(args->out, ",\"parent\":");
    if (args->info->has_parent)
    {
        mmgr_line_decimal(args->out, args->info->parent, 1u);
    }
    else
    {
        mmgr_line_put(args->out, "null");
    }
    mmgr_line_put(args->out, ",\"filters\":[");
    for (unsigned int at = 0u; at < args->info->filter_count; at += 1u)
    {
        const CliDebugFilter *const filter = &args->info->filters[at];
        mmgr_line_put(args->out, (at > 0u) ? ",{\"filter\":" : "{\"filter\":");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)filter->filter,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = filter->filter, .cap = POOL_BYTES}));
        mmgr_line_put(args->out, ",\"label\":");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)filter->label,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = filter->label, .cap = POOL_BYTES}));
        mmgr_line_put(args->out, filter->on ? ",\"on\":true}" : ",\"on\":false}");
    }
    const int can[7] = {args->info->conditions,  args->info->hits,           args->info->logs, args->info->memory,
                        args->info->disassembly, args->info->exception_info, args->info->data};
    const char *const names[7] = {"conditions", "hits", "logs", "memory", "disassembly", "exception_info", "data"};
    mmgr_line_ch(args->out, ']');
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        mmgr_line_put(args->out, ",\"");
        mmgr_line_put(args->out, names[at]);
        mmgr_line_put(args->out, can[at] ? "\":true" : "\":false");
    }
    mmgr_line_put(args->out, ",\"process\":");
    if (args->info->has_process)
    {
        mmgr_line_decimal(args->out, args->info->process, 1u);
    }
    else
    {
        mmgr_line_put(args->out, "null");
    }
    mmgr_line_put(args->out, args->info->step_back ? ",\"step_back\":true" : ",\"step_back\":false");
    mmgr_line_put(args->out, args->info->recorded ? ",\"recorded\":true}" : ",\"recorded\":false}");
}

static void cli_debug_sessions_run(const DebugOutErrMsgIdStepCfg *args)
{
    unsigned long long last = 0ULL;
    int written = 0;
    mmgr_line_ch(args->out, '[');
    // by number, the order that they started in
    for (;;)
    {
        const CliDebugSession *next = NULL;
        for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
        {
            const CliDebugSession *const one = &s_cli_debug.sessions[at];
            if (one->reserved && one->list_entries && (one->info.id > last) &&
                ((next == NULL) || (one->info.id < next->info.id)))
            {
                next = one;
            }
        }
        if (next == NULL)
        {
            break;
        }
        mmgr_line_put(args->out, written ? "," : "");
        EMBED_CALL(cli_debug_info_internal.info_write, CliDebugInfoCtx, .info = &next->info, .out = args->out);
        written = 1;
        last = next->info.id;
    }
    mmgr_line_ch(args->out, ']');
}

// One call of debug_sessions as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    const DebugOutErrMsgIdStepCfg *args;
} CliSessionsJobDebugSessions;

// the job of debug_sessions, run by the thread that holds the claim of the sessions
static void cli_debug_sessions_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliSessionsJobDebugSessions *const call = (const CliSessionsJobDebugSessions *)context;
    cli_debug_sessions_run(call->args);
}

void debug_sessions(const DebugOutErrMsgIdStepCfg *args)
{
    CliSessionsJobDebugSessions call = {args};
    cli_debug_run(cli_debug_sessions_job, &call);
}

static int cli_debug_running_run(void)
{
    int running = 0;
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        running = running || (s_cli_debug.sessions[at].reserved && s_cli_debug.sessions[at].list_entries);
    }
    return running;
}

// One call of debug_running as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliSessionsJobDebugRunning;

// the job of debug_running, run by the thread that holds the claim of the sessions
static void cli_debug_running_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobDebugRunning *const call = (CliSessionsJobDebugRunning *)context;
    call->result = cli_debug_running_run();
}

int debug_running(void)
{
    CliSessionsJobDebugRunning call = {0};
    cli_debug_run(cli_debug_running_job, &call);
    return call.result;
}

// The breakpoints that an answer placed: the session, their numbers and how many
typedef struct
{
    CliDebugSession *session;
    long long number[CLI_DEBUG_POSITIONED];
    unsigned int count;
} CliDebugPlaced;

// each breakpoint placed put after the session's, as many as its list holds, as a job of the sessions
static void debug_placed_job(void *context)
{
    // Explicit cast reads the context as the breakpoints placed
    const CliDebugPlaced *const placed = (const CliDebugPlaced *)context;
    CliDebugSession *const session = placed->session;
    for (unsigned int at = 0u; (at < placed->count) && (session->positioned_count < session->positioned_capacity);
         at += 1u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = session->positioned_cell,
                                .offset = (unsigned long long)session->positioned_count * sizeof(placed->number[at]),
                                .src = &placed->number[at],
                                .bytes = sizeof(placed->number[at])});
        session->positioned_count += 1u;
    }
}

static int cli_debug_set(const CliDebugSessionCtx *args)
{
    CliDebugAnswer *const answer = cli_debug_answer_alloc();
    mmgr_line_put(&answer->args.line, "{\"source\":{\"path\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &answer->args.line,
               .text_bytes = (const unsigned char *)args->file,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->file, .cap = POOL_BYTES}));
    mmgr_line_put(&answer->args.line, "},\"breakpoints\":");
    EMBED_CALL(cli_debug_session_internal.breakpoints_write, CliDebugSessionCtx, .json = args->json,
               .breakpoints = args->breakpoints, .out = &answer->args.line);
    mmgr_line_ch(&answer->args.line, '}');
    if (!EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx, .session = args->session,
                    .command = "setBreakpoints", .answer = answer, .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS,
                    .err_msg = args->err_msg))
    {
        EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
        return 0;
    }
    const Json *const reply = &answer->json;
    const unsigned int positioned = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                               .object = answer->root, .name = "breakpoints");
    // the numbers of the breakpoints placed, read out of the answer, then put in the session's list as one job
    CliDebugPlaced placed = {args->session, {0}, 0u};
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                          .array = positioned, .index = at) != JSON_NONE;
         at += 1u)
    {
        long long number = 0LL;
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                            .array = positioned, .index = at);
        if (!EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = reply,
                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                           .object = one, .name = "id"),
                        .value = &number))
        {
            continue;
        }
        if (placed.count < CLI_DEBUG_POSITIONED)
        {
            placed.number[placed.count] = number;
            placed.count += 1u;
        }
    }
    cli_debug_run(debug_placed_job, &placed);
    // each answer paired with the breakpoint requested in its turn, as many as both have
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u;
         (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply, .array = positioned,
                     .index = at) != JSON_NONE) &&
         (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                     .array = args->breakpoints, .index = at) != JSON_NONE);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                            .array = positioned, .index = at);
        unsigned long long line = 0ULL;
        if (EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                       .json = reply,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                          .object = one, .name = "line"),
                       .value_u64s = &line))
        {
            line = (line > 0ULL) ? line - 1ULL : 0ULL;
        }
        else
        {
            (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                             .json = args->json,
                             .node = EMBED_CALL(
                                 json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                 .object = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                      .json_read = args->json, .array = args->breakpoints, .index = at),
                                 .name = "line"),
                             .value_u64s = &line);
        }
        mmgr_line_put(args->out, (at > 0u) ? ",[" : "[");
        // a line retains its low 32 bits, as the window's line numbers are
        mmgr_line_decimal(args->out, line & 0xffffffffULL, 1u);
        mmgr_line_put(args->out, EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                                            .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                               .json_read = reply, .object = one, .name = "verified"))
                                     ? ",true]"
                                     : ",false]");
    }
    mmgr_line_ch(args->out, ']');
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
    return 1;
}

// The sessions that debug a file: the file, the number of each, and how many
typedef struct
{
    const char *path;
    unsigned long long id[CLI_DEBUG_SESSIONS];
    unsigned int count;
} CliDebugDebugging;

// the number of each listed session whose language debugs the file, as a job of the sessions
static void debug_debugging_job(void *context)
{
    // Explicit cast reads the context as the sessions that debug the file
    CliDebugDebugging *const debugging = (CliDebugDebugging *)context;
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        const CliDebugSession *const session = &s_cli_debug.sessions[at];
        if (session->reserved && session->list_entries &&
            EMBED_CALL(cli_debug_file_internal.allocs, CliDebugFileCtx, .language = session->info.language,
                       .file = debugging->path))
        {
            debugging->id[debugging->count] = session->info.id;
            debugging->count += 1u;
        }
    }
}

void debug_breakpoints(const DebugRootJsonCfg *args)
{
    char full[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = args->path, .joined = full);
    const unsigned long long start = args->out->at;
    int positioned = 0;
    CliDebugDebugging debugging = {args->path, {0ULL}, 0u};
    cli_debug_run(debug_debugging_job, &debugging);
    for (unsigned int at = 0u; at < debugging.count; at += 1u)
    {
        const int allocs = 1;
        const unsigned long long id = debugging.id[at];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        CliDebugSession *const reserved =
            allocs ? EMBED_CALL(cli_debug_err_msg_id_internal.take, CliDebugErrMsgIdCtx, .id = id, .err_msg = &err_msg)
                   : NULL;
        if (reserved == NULL)
        {
            continue;
        }
        // the call reports the first session's lines. It sets the others and passes over their lines
        const unsigned long long before = args->out->at;
        if (EMBED_CALL(cli_debug_session_internal.set, CliDebugSessionCtx, .session = reserved, .file = full,
                       .json = args->json, .breakpoints = args->breakpoints, .out = args->out, .err_msg = &err_msg) &&
            !positioned)
        {
            positioned = 1;
        }
        else
        {
            args->out->at = before;
        }
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = reserved);
    }
    if (!positioned)
    {
        args->out->at = start;
        mmgr_line_put(args->out, "null");
    }
}

static void cli_debug_process_run(const DebugCfg *args)
{
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        CliDebugSession *const session = &s_cli_debug.sessions[at];
        if (session->reserved && session->list_entries && (session->info.id == args->id))
        {
            session->info.has_process = 1;
            session->info.process = args->pid;
        }
    }
}

// One call of debug_process as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    const DebugCfg *args;
} CliSessionsJobDebugProcess;

// the job of debug_process, run by the thread that holds the claim of the sessions
static void cli_debug_process_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliSessionsJobDebugProcess *const call = (const CliSessionsJobDebugProcess *)context;
    cli_debug_process_run(call->args);
}

void debug_process(const DebugCfg *args)
{
    CliSessionsJobDebugProcess call = {args};
    cli_debug_run(cli_debug_process_job, &call);
}

// The session's own use given back on a thread of its own ends it, as an adapter's event, received on the adapter's
// reader. The adapter waits on that reader as the call lets it go.
//
// No caller waits for the thread, and the release works in cells of the pool. Thus it holds a pass of the pool. Where
// the pool closed first, the process ends, and the thread gives back nothing
static void session_free(void *context)
{
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx,
               .session = (CliDebugSession *)context);
    platform_pool_pass_left(&pass);
}

// The sessions that an end or a stop takes off the list: the session asked for, and whether its sessions go with
// it. Then whether every session goes, each session taken off, and how many
typedef struct
{
    unsigned long long id;
    int children;
    int every;
    CliDebugSession *ended[CLI_DEBUG_SESSIONS];
    unsigned int count;
} CliDebugEnding;

// Each session that the end or the stop names taken off the list, as a job of the sessions. That is the session, or
// every session, and where `children`, each session that it started, and each that they started in turn
static void debug_ending_job(void *context)
{
    // Explicit cast reads the context as the sessions to take off the list
    CliDebugEnding *const ending = (CliDebugEnding *)context;
    unsigned long long deleted[CLI_DEBUG_SESSIONS + 1u];
    unsigned int going = 1u;
    deleted[0] = ending->id;
    while (going > 0u)
    {
        going -= 1u;
        const unsigned long long one = deleted[going];
        for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
        {
            CliDebugSession *const session = &s_cli_debug.sessions[at];
            const int named = ending->every || (session->info.id == one) ||
                              (ending->children && session->info.has_parent && (session->info.parent == one));
            if (!session->reserved || !session->list_entries || !named)
            {
                continue;
            }
            session->list_entries = 0;
            ending->ended[ending->count] = session;
            ending->count += 1u;
            // Each session goes on the stack once at most, and the ending one never. The stack thus holds fewer than
            // CLI_DEBUG_SESSIONS, and the coverage report drops the test of its room, which never fails
            if (ending->children && (session->info.id != one) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/6
                (going < CLI_DEBUG_SESSIONS))
            {
                deleted[going] = session->info.id;
                going += 1u;
            }
        }
    }
}

void debug_end(const DebugCfg *args)
{
    CliDebugEnding ending = {.id = args->id, .children = 0, .every = 0, .count = 0u};
    cli_debug_run(debug_ending_job, &ending);
    if (ending.count == 0u)
    {
        return;
    }
    CliDebugSession *const ended = ending.ended[0];
    ended->provider = (Thread){session_free, ended};
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &ended->provider))
    {
        session_free(ended);
    }
}

void debug_stop(const DebugCfg *args)
{
    CliDebugEnding ending = {.id = args->id, .children = 1, .every = 0, .count = 0u};
    cli_debug_run(debug_ending_job, &ending);
    for (unsigned int at = 0u; at < ending.count; at += 1u)
    {
        EMBED_CALL(debug_dap.stop, DapCfg, .dap = ending.ended[at]->dap);
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = ending.ended[at]);
    }
}

void debug_stop_all(void)
{
    CliDebugEnding ending = {.id = 0ULL, .children = 0, .every = 1, .count = 0u};
    cli_debug_run(debug_ending_job, &ending);
    for (unsigned int at = 0u; at < ending.count; at += 1u)
    {
        EMBED_CALL(debug_dap.stop, DapCfg, .dap = ending.ended[at]->dap);
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = ending.ended[at]);
    }
}

// What a session starts with, as its start specifies. That is its language, the adapter that debugs it,
// and the program built where its language builds. Also the request, launch or attach, with its arguments, its name,
// and the session that started it

typedef struct
{
    const Json *json;
    unsigned int object;
    const char *name;
    char *out;
    unsigned long long capacity;
    VerbaLinea *err_msg;
    unsigned long long parent;
    char *language;
    CliDebugSession *place;
    const char *root;
    unsigned int start;
    CliDebugPlan *plan;
    Json *to;
} DebugStartCtx;

// a string member `name` of the object `object` of `json`, into `out`, sized for `capacity`. 1, or 0 with the member
// named as absent where it is not a string, or as too long where it passes `capacity`
EMBED_INLINE int start_field(const DebugStartCtx *args)
{
    const Json *json = args->json;
    unsigned int object = args->object;
    const char *name = args->name;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = object, .name = name),
                                        .length_pointer = NULL);
    if (text == NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "debug-start.missing-field",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    // a field cut short would name another program, file, host or language
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = args->capacity});
    if (length >= args->capacity)
    {
        command_line_message_put(&(MessageCfg){.id = "debug-start.field-too-long",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->out, .src = text, .bytes = length + 1u});
    return 1;
}

// the language of the session `parent`, into `language`. 1, or 0 where the list does not hold it
EMBED_INLINE int start_parent_language_run(const DebugStartCtx *args)
{
    int found = 0;
    for (unsigned int at = 0u; at < CLI_DEBUG_SESSIONS; at += 1u)
    {
        const CliDebugSession *const session = &s_cli_debug.sessions[at];
        if (session->reserved && session->list_entries && (session->info.id == args->parent))
        {
            memor.cpy(&(MemoriaCfg){
                .dst = args->language,
                .src = session->info.language,
                .bytes = cellul.len(&(CatenaFinitaCfg){.src = session->info.language, .cap = POOL_BYTES}) + 1u});
            found = 1;
        }
    }
    return found;
}

// One call of start_parent_language as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    const DebugStartCtx *args;
    int result;
} CliSessionsJobStartParentLanguage;

// the job of start_parent_language, run by the thread that holds the claim of the sessions
static void start_parent_language_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobStartParentLanguage *const call = (CliSessionsJobStartParentLanguage *)context;
    call->result = start_parent_language_run(call->args);
}

EMBED_INLINE int start_parent_language(const DebugStartCtx *args)
{
    CliSessionsJobStartParentLanguage call = {args, 0};
    cli_debug_run(start_parent_language_job, &call);
    return call.result;
}

// the language and the adapter, read into `plan`. For a C file of a CMake or Meson build that impero configured, also
// the program that the build makes from it. 1, or 0 with why given
EMBED_INLINE int start_adapter(const DebugStartCtx *args)
{
    const char *root = args->root;
    const Json *json = args->json;
    VerbaLinea *err_msg = args->err_msg;
    Json *const to = args->to;
    char path[PATH_MAX_LEN];
    unsigned long long parent = 0ULL;
    args->plan->has_created = 0;
    if ((cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "file", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "process", .cap = POOL_BYTES})))
    {
        if (!EMBED_CALL(start_field, DebugStartCtx, .json = json, .object = args->start, .name = "language",
                        .out = args->plan->language, .capacity = sizeof(args->plan->language), .err_msg = err_msg))
        {
            return 0;
        }
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "test", .cap = POOL_BYTES}))
    {
        if (!EMBED_CALL(start_field, DebugStartCtx, .json = json, .object = args->start, .name = "id",
                        .out = args->plan->id, .capacity = sizeof(args->plan->id), .err_msg = err_msg))
        {
            return 0;
        }
        memor.cpy(&(MemoriaCfg){
            .dst = args->plan->language,
            .src = EMBED_CALL(cli_cargo_tests_id.cargo_is_rust, CliCargoTestsIdCfg, .id = args->plan->id) ? "rust"
                                                                                                          : "python",
            .bytes = cellul.len(&(CatenaFinitaCfg){
                         .src = EMBED_CALL(cli_cargo_tests_id.cargo_is_rust, CliCargoTestsIdCfg, .id = args->plan->id)
                                    ? "rust"
                                    : "python",
                         .cap = POOL_BYTES}) +
                     1u});
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "child", .cap = POOL_BYTES}))
    {
        if (!EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                        .json = json,
                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                           .object = args->start, .name = "parent"),
                        .value_u64s = &parent))
        {
            mmgr_line_put(err_msg, command_line_message("debug-start.missing-field-parent"));
            return 0;
        }
        if (!EMBED_CALL(start_parent_language, DebugStartCtx, .parent = parent, .language = args->plan->language))
        {
            mmgr_line_put(err_msg, command_line_message("debug-session.session-ended"));
            return 0;
        }
    }
    else if ((cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "address", .cap = POOL_BYTES})) ||
             (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "record", .cap = POOL_BYTES})))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->plan->language,
                                .src = "python",
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = "python", .cap = POOL_BYTES}) + 1u});
    }
    else
    {
        command_line_message_put(&(MessageCfg){.id = "debug-start.unknown-variant-expected-one",
                                               .out = err_msg,
                                               .names = (const char *const[]){"type"},
                                               .values = (const char *const[]){args->plan->type},
                                               .count = 1u});
        return 0;
    }
    args->plan->recording =
        (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "record", .cap = POOL_BYTES}));
    if ((cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "file", .cap = POOL_BYTES})) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->language, .other = "c", .cap = POOL_BYTES})))
    {
        char full[PATH_MAX_LEN];
        if (!EMBED_CALL(start_field, DebugStartCtx, .json = json, .object = args->start, .name = "path", .out = path,
                        .capacity = sizeof(path), .err_msg = err_msg))
        {
            return 0;
        }
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = path, .joined = full);
        args->plan->has_created = EMBED_CALL(cli_compile_db_root_file.program_get, CliCompileDbRootFileCfg,
                                             .root = root, .file = full, .program = &args->plan->made);
    }
    if (args->plan->recording)
    {
        args->plan->spec = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->spec,
                   .name = "program",
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = to, .text = "orior", .length = 5ULL));
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->spec,
                   .name = "launch",
                   .value = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT));
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->plan->tool,
                                             .src = command_line_message("debug-start.orior-recorder"),
                                             .cap = sizeof(args->plan->tool)});
        args->plan->tool_id[0] = '\0';
        args->plan->program[0] = '\0';
        return 1;
    }
    const char *ahead;
    if (!args->plan->has_created)
    {
        ahead = "";
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->made.compiler, .other = "GNU", .cap = POOL_BYTES}))
    {
        ahead = "gcc";
    }
    else
    {
        ahead = "llvm";
    }
    return EMBED_CALL(cli_debug_err_msg_internal.adapter, CliDebugErrMsgCtx, .language = args->plan->language,
                      .ahead = ahead, .json_out = to, .spec = &args->plan->spec, .tool = args->plan->tool,
                      .tool_id = args->plan->tool_id, .program = args->plan->program, .err_msg = err_msg);
}

// the launch of a file: the program built where its language builds, or the file itself where it runs from its source
EMBED_INLINE int start_file(const DebugStartCtx *args)
{
    const char *root = args->root;
    const Json *json = args->json;
    VerbaLinea *err_msg = args->err_msg;
    Json *const to = args->to;
    char path[PATH_MAX_LEN];
    char file[PATH_MAX_LEN];
    char program[PATH_MAX_LEN];
    int built = 0;
    if (!EMBED_CALL(start_field, DebugStartCtx, .json = json, .object = args->start, .name = "path", .out = path,
                    .capacity = sizeof(path), .err_msg = err_msg))
    {
        return 0;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = path, .joined = file);
    if (args->plan->has_created)
    {
        built = EMBED_CALL(cli_debug_err_msg_program_internal.build_program, CliDebugErrMsgProgramCtx,
                           .made = &args->plan->made, .program = program, .err_msg = err_msg);
        if (!built)
        {
            return 0;
        }
    }
    else if (!EMBED_CALL(cli_debug_err_msg_language_internal.build, CliDebugErrMsgLanguageCtx, .root = root,
                         .path = file, .language = args->plan->language, .ahead = args->plan->tool_id,
                         .program = program, .built = &built, .err_msg = err_msg))
    {
        return 0;
    }
    const char *const names[3] = {"program", "path", "root"};
    const char *const withs[3] = {built ? program : file, file, root};
    args->plan->request = "launch";
    args->plan->arguments =
        EMBED_CALL(cli_debug_json_internal.fill, CliDebugJsonCtx, .to = to, .json = to,
                   .from = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = to,
                                      .object = args->plan->spec, .name = "launch"),
                   .names = names, .withs = withs, .count = 3u, .numbered = 0);
    memor.cpy(&(MemoriaCfg){.dst = args->plan->name,
                            .src = path,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u});
    return 1;
}

// the launch of one test: a Rust test's program, built as cargo test builds it, run for that test alone. Or pytest run
// on a Python test, in place of a program
EMBED_INLINE int start_test(const DebugStartCtx *args)
{
    const char *root = args->root;
    VerbaLinea *err_msg = args->err_msg;
    Json *const to = args->to;
    const unsigned int launch = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = to,
                                           .object = args->plan->spec, .name = "launch");
    args->plan->request = "launch";
    memor.cpy(&(MemoriaCfg){.dst = args->plan->name,
                            .src = args->plan->id,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->plan->id, .cap = POOL_BYTES}) + 1u});
    if (EMBED_CALL(cli_cargo_tests_id.cargo_is_rust, CliCargoTestsIdCfg, .id = args->plan->id))
    {
        char program[PATH_MAX_LEN];
        char full[PATH_MAX_LEN];
        char folder[PATH_MAX_LEN];
        if (!EMBED_CALL(cli_cargo_tests_id.cargo_binary, CliCargoTestsIdCfg, .root = root, .id = args->plan->id,
                        .program = program, .full = full, .package = folder, .err_msg = err_msg))
        {
            return 0;
        }
        const char *const names[3] = {"program", "path", "root"};
        const char *const withs[3] = {program, "", folder};
        args->plan->arguments = EMBED_CALL(cli_debug_json_internal.fill, CliDebugJsonCtx, .to = to, .json = to,
                                           .from = launch, .names = names, .withs = withs, .count = 3u, .numbered = 0);
        if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = to,
                        .node = args->plan->arguments, .type = CFG_JSON_OBJECT))
        {
            args->plan->arguments =
                EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT);
        }
        const char *const words[4] = {full, "--exact", "--nocapture", "--test-threads=1"};
        const unsigned int args_local =
            EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_ARRAY);
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = to, .array = args_local,
                       .value =
                           EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                      .json = to, .text = words[at],
                                      .length = cellul.len(&(CatenaFinitaCfg){.src = words[at], .cap = POOL_BYTES})));
        }
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->arguments,
                   .name = "args", .value = args_local);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->arguments,
                   .name = "cwd",
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = to, .text = folder,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = folder, .cap = POOL_BYTES})));
        return 1;
    }
    const char *const names[3] = {"program", "path", "root"};
    const char *const withs[3] = {"", "", root};
    args->plan->arguments = EMBED_CALL(cli_debug_json_internal.fill, CliDebugJsonCtx, .to = to, .json = to,
                                       .from = launch, .names = names, .withs = withs, .count = 3u, .numbered = 0);
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = to, .node = args->plan->arguments,
                   .type = CFG_JSON_OBJECT))
    {
        char python[PATH_MAX_LEN];
        const char *const words[4] = {args->plan->id, "-p", "no:cacheprovider", "-q"};
        const unsigned int args_local =
            EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_ARRAY);
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = to, .array = args_local,
                       .value =
                           EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                      .json = to, .text = words[at],
                                      .length = cellul.len(&(CatenaFinitaCfg){.src = words[at], .cap = POOL_BYTES})));
        }
        EMBED_CALL(json_tree_object_name.json_remove, JsonTreeObjectNameCfg, .json = to,
                   .object = args->plan->arguments, .name = "program");
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->arguments,
                   .name = "module",
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = to, .text = "pytest", .length = 6ULL));
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->arguments,
                   .name = "args", .value = args_local);
        if (EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
        {
            EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to,
                       .object = args->plan->arguments, .name = "python",
                       .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                           .json = to, .text = python,
                                           .length = cellul.len(&(CatenaFinitaCfg){.src = python, .cap = POOL_BYTES})));
        }
    }
    return 1;
}

// the attach to a process by its number, its native code where a session started it
EMBED_INLINE int start_process(const DebugStartCtx *args)
{
    const Json *json = args->json;
    Json *const to = args->to;
    unsigned long long pid = 0ULL;
    if (!EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx, .json = json,
                    .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                       .object = args->start, .name = "pid"),
                    .value_u64s = &pid) ||
        (pid > 0xffffffffULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("debug-start.missing-field-pid"));
        return 0;
    }
    args->plan->has_parent =
        EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx, .json = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->start, .name = "parent"),
                   .value_u64s = &args->plan->parent);
    args->plan->has_pid = 1;
    args->plan->pid = (unsigned int)pid;
    char number[32];
    VerbaLinea pid_line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal(&pid_line, pid, 1u);
    mmgr_line_finish(&pid_line);
    unsigned int template = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = to,
                                       .object = args->plan->spec, .name = "attach");
    if (template == JSON_NONE)
    {
        template = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = template, .name = "pid",
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = to, .text = "{pid}", .length = 5ULL));
    }
    const char *const names[2] = {"pid", "root"};
    const char *const withs[2] = {number, args->root};
    args->plan->request = "attach";
    args->plan->arguments = EMBED_CALL(cli_debug_json_internal.fill, CliDebugJsonCtx, .to = to, .json = to,
                                       .from = template, .names = names, .withs = withs, .count = 2u, .numbered = 1);
    VerbaLinea name = {args->plan->name, sizeof(args->plan->name), 0ULL};
    command_line_message_put(
        &(MessageCfg){.id = args->plan->has_parent ? "debug-start.process-native" : "debug-start.process",
                      .out = &name,
                      .names = (const char *const[]){"pid"},
                      .values = (const char *const[]){number},
                      .count = 1u});
    mmgr_line_finish(&name);
    return 1;
}

// the attach to a debugger that listens at an address, and to the child that a session's program started
EMBED_INLINE int start_reach(const DebugStartCtx *args)
{
    const Json *json = args->json;
    Json *const to = args->to;
    args->plan->request = "attach";
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "child", .cap = POOL_BYTES}))
    {
        const unsigned int config = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                               .object = args->start, .name = "config");
        (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                         .json = json,
                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = args->start, .name = "parent"),
                         .value_u64s = &args->plan->parent);
        args->plan->has_parent = 1;
        args->plan->arguments =
            (config != JSON_NONE)
                ? EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .to = to, .from = json, .node = config)
                : EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_NULL);
        const char *const named =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = config, .name = "name"),
                       .length_pointer = NULL);
        unsigned long long sub = 0ULL;
        VerbaLinea name = {args->plan->name, sizeof(args->plan->name), 0ULL};
        if (named != NULL)
        {
            mmgr_line_put(&name, named);
        }
        else if (EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                            .json = json,
                            .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                               .object = config, .name = "subProcessId"),
                            .value_u64s = &sub))
        {
            mmgr_line_put(&name, "process ");
            mmgr_line_decimal(&name, sub, 1u);
        }
        else
        {
            mmgr_line_put(&name, "child");
        }
        mmgr_line_finish(&name);
        const unsigned int connect = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                .object = config, .name = "connect");
        unsigned long long port = 0ULL;
        args->plan->listening = EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned,
                                           CliDebugJsonNodeValueU64sCtx, .json = json,
                                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                              .json_read = json, .object = connect, .name = "port"),
                                           .value_u64s = &port);
        // a port retains its low 16 bits, as the protocol's ports are
        args->plan->port = (unsigned int)(port & 0xffffULL);
        const char *const host =
            EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = connect, .name = "host"),
                       .fallback = "127.0.0.1");
        // a host cut short would reach another machine
        const embed_word host_length = cellul.len(&(CatenaFinitaCfg){.src = host, .cap = sizeof(args->plan->host)});
        if (host_length >= sizeof(args->plan->host))
        {
            command_line_message_put(&(MessageCfg){.id = "debug-start.field-too-long",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){"host"},
                                                   .count = 1u});
            return 0;
        }
        memor.cpy(&(MemoriaCfg){.dst = args->plan->host, .src = host, .bytes = host_length + 1u});
        args->plan->ends_program = 1;
        return 1;
    }
    unsigned long long port = 0ULL;
    if (!EMBED_CALL(start_field, DebugStartCtx, .json = json, .object = args->start, .name = "host",
                    .out = args->plan->host, .capacity = sizeof(args->plan->host), .err_msg = args->err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx, .json = json,
                    .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                       .object = args->start, .name = "port"),
                    .value_u64s = &port) ||
        (port > 0xffffULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("debug-start.missing-field-port"));
        return 0;
    }
    args->plan->port = (unsigned int)port;
    args->plan->listening = 1;
    args->plan->ends_program = 0;
    args->plan->arguments = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT);
    const unsigned int connect =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT);
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = connect, .name = "host",
               .value =
                   EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg, .json = to,
                              .text = args->plan->host,
                              .length = cellul.len(&(CatenaFinitaCfg){.src = args->plan->host, .cap = POOL_BYTES})));
    char number[32];
    VerbaLinea port_line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal(&port_line, port, 1u);
    mmgr_line_finish(&port_line);
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = connect, .name = "port",
               .value = EMBED_CALL(json_tree_text_length_type.json_number_init, JsonTreeTextLengthTypeCfg, .json = to,
                                   .text = number));
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->arguments,
               .name = "connect", .value = connect);
    const char *const remote =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->start, .name = "remote"),
                   .length_pointer = NULL);
    if ((remote != NULL) && (remote[0] != '\0'))
    {
        const unsigned int mappings =
            EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_ARRAY);
        const unsigned int mapping =
            EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = mapping,
                   .name = "localRoot",
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = to, .text = args->root,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES})));
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = mapping,
                   .name = "remoteRoot",
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = to, .text = remote,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = remote, .cap = POOL_BYTES})));
        EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = to, .array = mappings, .value = mapping);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->arguments,
                   .name = "pathMappings", .value = mappings);
    }
    VerbaLinea name = {args->plan->name, sizeof(args->plan->name), 0ULL};
    mmgr_line_put(&name, args->plan->host);
    mmgr_line_ch(&name, ':');
    mmgr_line_put(&name, number);
    mmgr_line_finish(&name);
    return 1;
}

// the spec and the arguments the session starts with made into `to`, a tree of the max they take: 1, or 0 with why
// given
static int plan_made(const CliDebugStartCfg *args, Json *const to)
{
    const Json *json = args->json;
    memor.set(&(MemoriaCfg){.dst = args->plan, .val = 0, .bytes = sizeof(*args->plan)});
    if (!EMBED_CALL(start_field, DebugStartCtx, .json = json, .object = args->start, .name = "type",
                    .out = args->plan->type, .capacity = sizeof(args->plan->type), .err_msg = args->err_msg) ||
        !EMBED_CALL(start_adapter, DebugStartCtx, .place = args->place, .to = to, .root = args->root, .json = json,
                    .start = args->start, .plan = args->plan, .err_msg = args->err_msg))
    {
        return 0;
    }
    int made = 0;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "file", .cap = POOL_BYTES}))
    {
        made = EMBED_CALL(start_file, DebugStartCtx, .place = args->place, .to = to, .root = args->root, .json = json,
                          .start = args->start, .plan = args->plan, .err_msg = args->err_msg);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "test", .cap = POOL_BYTES}))
    {
        made = EMBED_CALL(start_test, DebugStartCtx, .place = args->place, .to = to, .root = args->root,
                          .plan = args->plan, .err_msg = args->err_msg);
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "process", .cap = POOL_BYTES}))
    {
        made = EMBED_CALL(start_process, DebugStartCtx, .place = args->place, .to = to, .root = args->root,
                          .json = json, .start = args->start, .plan = args->plan, .err_msg = args->err_msg);
    }
    else if (args->plan->recording)
    {
        char path[PATH_MAX_LEN];
        char full[PATH_MAX_LEN];
        char python[PATH_MAX_LEN];
        made = EMBED_CALL(start_field, DebugStartCtx, .json = json, .object = args->start, .name = "path", .out = path,
                          .capacity = sizeof(path), .err_msg = args->err_msg);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = path, .joined = full);
        python[0] = '\0';
        (void)EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python);
        args->plan->request = "launch";
        args->plan->arguments =
            EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->arguments,
                   .name = "program",
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = to, .text = full,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = full, .cap = POOL_BYTES})));
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->arguments,
                   .name = "python",
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = to, .text = python,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = python, .cap = POOL_BYTES})));
        memor.cpy(&(MemoriaCfg){.dst = args->plan->name,
                                .src = path,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1u});
    }
    else
    {
        made = EMBED_CALL(start_reach, DebugStartCtx, .place = args->place, .to = to, .root = args->root, .json = json,
                          .start = args->start, .plan = args->plan, .err_msg = args->err_msg);
    }
    if (!made)
    {
        return 0;
    }
    const int launch =
        (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->request, .other = "launch", .cap = POOL_BYTES}));
    if (launch && (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->language, .other = "python", .cap = POOL_BYTES})) &&
        !args->plan->recording &&
        EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = to, .node = args->plan->arguments,
                   .type = CFG_JSON_OBJECT))
    {
        // the adapter debugs the processes that a Python program starts with it
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->arguments,
                   .name = "subProcess",
                   .value = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_TRUE));
    }
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "child", .cap = POOL_BYTES}))
    {
        EMBED_CALL(cli_debug_json_language_internal.step_arguments, CliDebugJsonLanguageCtx,
                   .language = args->plan->language, .json = json,
                   .stepping = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = args->options, .name = "stepping"),
                   .to = to, .arguments = args->plan->arguments);
    }
    if (EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->options, .name = "entry")) &&
        launch)
    {
        if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = to,
                        .node = args->plan->arguments, .type = CFG_JSON_OBJECT))
        {
            args->plan->arguments =
                EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT);
        }
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->arguments,
                   .name = "stopOnEntry",
                   .value = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_TRUE));
    }
    if (to->full)
    {
        mmgr_line_put(args->err_msg, command_line_message("debug-start.session-s-start-does"));
        return 0;
    }
    return 1;
}

int cli_debug_plan(const CliDebugStartCfg *args)
{
    // the tree built in a cell of this call, then stored in a movable cell that the place owns until the call frees it
    Json made;
    if (!EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = &made,
                    .nodes_max = CLI_DEBUG_START_NODES, .text_max = CLI_DEBUG_START_TEXT, .owner = g_debug_owner))
    {
        mmgr_line_put(args->err_msg, command_line_message("debug-start.not-enough-memory-start"));
        return 0;
    }
    const int planned =
        plan_made(args, &made) && EMBED_CALL(json_tree_stored.json_stored, JsonTreeStoredCfg, .json_read = &made,
                                             .stored = &args->place->start, .owner = g_debug_owner);
    g_platform_guard->buf_release(made.node, g_debug_owner);
    return planned;
}

// A session started as its plan specifies. The call starts the adapter, connects to it, or runs it in
// orior, and tells it who requests. It launches the program or attaches to it. Once the adapter reports that it is
// ready, the call sets the breakpoints and the exceptions to stop on. Last, it lists the session

// the max words that an adapter starts with
#define CLI_DEBUG_ADAPTER_WORDS 64u

typedef struct
{
    CliDebugSession *place;
    const char *root;
    const CliDebugPlan *plan;
    VerbaLinea *err_msg;
    const CliDebugSession *position_read;
    const CliDebugAnswer *answer;
    const Json *json;
    unsigned int options;
    CliDebugInfo *info;
    const CliDebugInfo *info_read;
    unsigned long long milliseconds;
} DebugLaunchCtx;

// the adapter started as the plan specifies. For a recorded run it runs in impero, and where a debugger already listens
// the call connects to it. Else its program starts with the spec's words and PATH. The adapter, or NULL with why given
EMBED_INLINE Dap *launch_adapter_from(const DebugLaunchCtx *args)
{
    const char *root = args->root;
    VerbaLinea *err_msg = args->err_msg;
    const Json *const json = args->json;
    if (args->plan->recording)
    {
        void *const replay = EMBED_CALL(cli_recording.begin, CliRecordingCfg, .root = root);
        if (replay == NULL)
        {
            mmgr_line_put(err_msg, command_line_message("debug-launch.not-enough-memory-replay"));
            return NULL;
        }
        return EMBED_CALL(dap_emit.within, DapEmitCfg, .serve = cli_recording_serve, .serve_context = replay,
                          .emit = cli_debug_event, .context = args->place, .err_msg = err_msg);
    }
    if (args->plan->listening)
    {
        return EMBED_CALL(dap_ends_program.connect, DapEndsProgramCfg, .host = args->plan->host,
                          .port = args->plan->port, .ends_program = args->plan->ends_program, .emit = cli_debug_event,
                          .context = args->place, .err_msg = err_msg);
    }
    static char s_path[CLI_DEBUG_SESSIONS][PATH_TEXT];
    const unsigned int session_at = (unsigned int)(args->place - s_cli_debug.sessions);
    // The tools whose folders the adapter's spec puts first on its PATH, as lldb-dap loads the library of a Python.
    // Each folder is where imp finds the tool, and a tool that imp does not find puts none there
    const unsigned int tools = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = args->plan->spec, .name = "pathTools");
    const unsigned int first = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                          .node = tools, .type = CFG_JSON_ARRAY)
                                   ? json->node[tools].first
                                   : JSON_NONE;
    unsigned int named = 0u;
    for (unsigned int item = first; item != JSON_NONE; item = json->node[item].next)
    {
        named += 1u;
    }
    // the folders for the PATH's writer, in a cell of this call given back after it
    char (*const ahead)[PATH_MAX_LEN] =
        (named != 0u) ? g_platform_guard->temporary_buf_alloc((unsigned long long)named * PATH_MAX_LEN, g_debug_owner)
                      : NULL;
    unsigned int found = 0u;
    for (unsigned int item = first; (ahead != NULL) && (item != JSON_NONE); item = json->node[item].next)
    {
        const char *const id = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                          .node = item, .length_pointer = NULL);
        if ((id != NULL) &&
            EMBED_CALL(toolchains_id_folder.found, ToolchainsIdFolderCfg, .id = id, .folder = ahead[found]))
        {
            found += 1u;
        }
    }
    EMBED_CALL(toolchains_count_path.run_path_with, ToolchainsCountPathCfg,
               .ahead = (const char (*)[PATH_MAX_LEN])ahead, .count = found, .path = s_path[session_at],
               .size = sizeof(s_path[session_at]));
    g_platform_guard->buf_release(ahead, g_debug_owner);
    const char *words[CLI_DEBUG_ADAPTER_WORDS];
    unsigned int count = 0u;
    const unsigned int arguments = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = args->plan->spec, .name = "args");
    for (unsigned int at = 0u; (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                           .array = arguments, .index = at) != JSON_NONE) &&
                               (count < CLI_DEBUG_ADAPTER_WORDS);
         at += 1u)
    {
        words[count] = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = json,
                                  .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                     .json_read = json, .array = arguments, .index = at),
                                  .fallback = "");
        count += 1u;
    }
    return EMBED_CALL(
        dap_program.start, DapProgramCfg, .program = args->plan->program, .request = words, .count = count,
        .folder = root, .path = s_path[session_at],
        .ends_program = cellul.eq(&(CatenaFinitaCfg){.src = args->plan->request, .other = "launch", .cap = POOL_BYTES}),
        .emit = cli_debug_event, .context = args->place, .err_msg = err_msg);
}

// the adapter started as above, the session's start read out of its stored cell into a tree of this call
EMBED_INLINE Dap *launch_adapter(const DebugLaunchCtx *args)
{
    Json start;
    if (!EMBED_CALL(json_tree_stored.json_pinned, JsonTreeStoredCfg, .stored_read = &args->place->start,
                    .json = &start))
    {
        mmgr_line_put(args->err_msg, command_line_message("debug-launch.cannot-read-start-session"));
        return NULL;
    }
    Dap *const adapter = EMBED_CALL(launch_adapter_from, DebugLaunchCtx, .place = args->place, .root = args->root,
                                    .plan = args->plan, .err_msg = args->err_msg, .json = &start);
    g_platform_guard->buf_release(start.node, g_debug_owner);
    return adapter;
}

// a start that failed after its adapter started. The adapter's last complaint and the line that installs it go after
// why. The call stops the adapter and lets the session's place go
EMBED_INLINE int launch_fail(const DebugLaunchCtx *args)
{
    char complaint[ERR_MSG_MAX_LEN];
    VerbaLinea complaint_line = {complaint, sizeof(complaint), 0ULL};
    EMBED_CALL(debug_dap.complaint, DapCfg, .dap = args->place->dap, .out = &complaint_line);
    EMBED_CALL(debug_dap.stop, DapCfg, .dap = args->place->dap);
    if (complaint_line.at > 0ULL)
    {
        mmgr_line_put(args->err_msg, ": ");
        mmgr_line_put_n(args->err_msg, complaint_line.out, complaint_line.at);
    }
    // the session's start read out of its stored cell into a tree of this call
    Json start;
    const int pinned =
        EMBED_CALL(json_tree_stored.json_pinned, JsonTreeStoredCfg, .stored_read = &args->place->start, .json = &start);
    const char *const setup =
        pinned ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &start,
                            .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &start,
                                               .object = args->plan->spec, .name = "setup"),
                            .length_pointer = NULL)
               : NULL;
    if (setup != NULL)
    {
        const char *const program =
            EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = &start,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &start,
                                          .object = args->plan->spec, .name = "program"),
                       .fallback = "");
        mmgr_line_ch(args->err_msg, '\n');
        command_line_message_put(&(MessageCfg){.id = "debug-launch.setup-installs",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"setup", "program"},
                                               .values = (const char *const[]){setup, program},
                                               .count = 2u});
    }
    if (pinned)
    {
        g_platform_guard->buf_release(start.node, g_debug_owner);
    }
    EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = args->place);
    return 0;
}

// what the session is, as the adapter's capabilities report what it can do, read into `info`
EMBED_INLINE void launch_info(const DebugLaunchCtx *args)
{
    const Json *json = args->json;
    const Json *const reply = &args->answer->json;
    const unsigned int capabilities = args->answer->root;
    const unsigned int exceptions = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                               .object = args->options, .name = "exceptions");
    const unsigned int filters = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                            .object = capabilities, .name = "exceptionBreakpointFilters");
    memor.set(&(MemoriaCfg){.dst = args->info, .val = 0, .bytes = sizeof(*args->info)});
    args->info->id = args->position_read->info.id;
    memor.cpy(&(MemoriaCfg){.dst = args->info->name,
                            .src = args->plan->name,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->plan->name, .cap = POOL_BYTES}) + 1u});
    memor.cpy(&(MemoriaCfg){.dst = args->info->tool,
                            .src = args->plan->tool,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->plan->tool, .cap = POOL_BYTES}) + 1u});
    memor.cpy(
        &(MemoriaCfg){.dst = args->info->language,
                      .src = args->plan->language,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->plan->language, .cap = POOL_BYTES}) + 1u});
    args->info->has_parent = args->plan->has_parent;
    args->info->parent = args->plan->parent;
    for (unsigned int at = 0u; (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                           .array = filters, .index = at) != JSON_NONE) &&
                               (args->info->filter_count < CLI_DEBUG_FILTERS);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                            .array = filters, .index = at);
        const char *const filter =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = reply,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                          .object = one, .name = "filter"),
                       .length_pointer = NULL);
        // a filter is the adapter's own id for it, and one cut short names none. The read skips it, as one with none
        if ((filter == NULL) || (cellul.len(&(CatenaFinitaCfg){.src = filter, .cap = NAME_MAX_LEN}) == NAME_MAX_LEN))
        {
            continue;
        }
        CliDebugFilter *const session_at = &args->info->filters[args->info->filter_count];
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = session_at->filter, .src = filter, .cap = sizeof(session_at->filter)});
        // the label is for display alone, and one past its room shows cut to it
        (void)cellul.copy(&(CatenaFinitaCfg){
            .dst = session_at->label,
            .src = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = reply,
                              .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                                 .object = one, .name = "label"),
                              .fallback = filter),
            .cap = sizeof(session_at->label)});
        session_at->on = 0;
        for (unsigned int on = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = exceptions, .index = on) != JSON_NONE;
             on += 1u)
        {
            const char *const named =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = exceptions, .index = on),
                           .length_pointer = NULL);
            session_at->on =
                session_at->on ||
                ((named != NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = filter, .cap = POOL_BYTES})));
        }
        args->info->filter_count += 1u;
    }
    args->info->conditions =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsConditionalBreakpoints"));
    args->info->hits =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsHitConditionalBreakpoints"));
    args->info->logs =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsLogPoints"));
    args->info->memory =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsReadMemoryRequest"));
    args->info->disassembly =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsDisassembleRequest"));
    args->info->data =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsDataBreakpoints"));
    args->info->exception_info =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsExceptionInfoRequest"));
    args->info->step_back =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsStepBack"));
    args->info->recorded = args->plan->recording;
    args->info->has_process = args->plan->has_pid;
    args->info->process = args->plan->pid;
}

// each file's breakpoints set in the session where it debugs the file's language, and the exceptions it stops on
static void launch_configure(const DebugLaunchCtx *args)
{
    const char *root = args->root;
    const Json *json = args->json;
    static char s_positioned[CLI_DEBUG_SESSIONS][1u << 16u];
    const unsigned int session_at = (unsigned int)(args->place - s_cli_debug.sessions);
    const unsigned int breakpoints = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                .object = args->options, .name = "breakpoints");
    const unsigned int first = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                          .node = breakpoints, .type = CFG_JSON_OBJECT)
                                   ? json->node[breakpoints].first
                                   : JSON_NONE;
    for (unsigned int file = first; file != JSON_NONE; file = json->node[file].next)
    {
        const char *const path = json->text + json->node[file].key;
        if (!EMBED_CALL(cli_debug_file_internal.allocs, CliDebugFileCtx, .language = args->info_read->language,
                        .file = path))
        {
            continue;
        }
        char full[PATH_MAX_LEN];
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea positioned = {s_positioned[session_at], sizeof(s_positioned[session_at]), 0ULL};
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = path, .joined = full);
        (void)EMBED_CALL(cli_debug_session_internal.set, CliDebugSessionCtx, .session = args->place, .file = full,
                         .json = json, .breakpoints = file, .out = &positioned, .err_msg = &err_msg);
    }
    CliDebugAnswer *const answer = cli_debug_answer_alloc();
    mmgr_line_put(&answer->args.line, "{\"filters\":[");
    unsigned int written = 0u;
    for (unsigned int at = 0u; at < args->info_read->filter_count; at += 1u)
    {
        if (args->info_read->filters[at].on)
        {
            mmgr_line_put(&answer->args.line, (written > 0u) ? "," : "");
            EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &answer->args.line,
                       .text_bytes = (const unsigned char *)args->info_read->filters[at].filter,
                       .length = cellul.len(
                           &(CatenaFinitaCfg){.src = args->info_read->filters[at].filter, .cap = POOL_BYTES}));
            written += 1u;
        }
    }
    mmgr_line_put(&answer->args.line, "]}");
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx, .session = args->place,
                     .command = "setExceptionBreakpoints", .answer = answer, .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS,
                     .err_msg = &err_msg);
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
}

// whether the adapter sent its `initialized` event within `milliseconds`
EMBED_INLINE int launch_initialized_within(const DebugLaunchCtx *args)
{
    unsigned long long milliseconds = args->milliseconds;
    const unsigned long long until = clock_milliseconds() + milliseconds;
    // the call reads the wake before the test. Thus an event that comes between the two ends the wait at once
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_cli_debug.wake);
        const unsigned long long now = clock_milliseconds();
        if (EMBED_ATOMIC_LOAD(&args->place->initialized) || (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &s_cli_debug.wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    const int initialized = (int)EMBED_ATOMIC_LOAD(&args->place->initialized);
    return initialized;
}

// a place that a start could not use given back, its lists and its tree with it, as a job of the sessions
static void debug_unplaced_job(void *context)
{
    // Explicit cast reads the context as the place of the session
    CliDebugSession *const place = (CliDebugSession *)context;
    EMBED_CALL(cli_debug_session_err_msg_internal.lists_released, CliDebugSessionErrMsgCtx, .session = place);
    json_stored_release(&(JsonStoredCfg){.stored = &place->start});
    place->reserved = 0;
}

// the next number of a session given to the place, as a job of the sessions
static void debug_numbered_job(void *context)
{
    // Explicit cast reads the context as the place of the session
    CliDebugSession *const place = (CliDebugSession *)context;
    s_cli_debug.next += 1ULL;
    place->info.id = s_cli_debug.next;
}

// A session that a start lists: its place and what it is
typedef struct
{
    CliDebugSession *place;
    const CliDebugInfo *info;
} CliDebugListing;

// the session put in its place and listed, as a job of the sessions
static void debug_listed_job(void *context)
{
    // Explicit cast reads the context as the session that the start lists
    const CliDebugListing *const listing = (const CliDebugListing *)context;
    listing->place->info = *listing->info;
    listing->place->list_entries = 1;
}

int debug_start(const DebugRootCfg *args)
{
    DebugSink sink = args->sink;
    VerbaLinea *err_msg = args->err_msg;
    // the plan joins each file to the tree, and the adapter's spec takes the tree as its folder
    if (args->root == NULL)
    {
        mmgr_line_put(err_msg, command_line_message("root.no-folder-open"));
        return 0;
    }
    CliDebugSession *const place = cli_debug_position();
    if (place == NULL)
    {
        mmgr_line_put(err_msg, command_line_message("debug-launch.four-debug-sessions-run"));
        return 0;
    }
    CliDebugPlan plan;
    if (!EMBED_CALL(cli_debug_start_table.debug_plan, CliDebugStartCfg, .place = place, .root = args->root,
                    .json = args->json, .start = args->start, .options = args->options, .plan = &plan,
                    .err_msg = err_msg))
    {
        cli_debug_run(debug_unplaced_job, place);
        return 0;
    }
    cli_debug_run(debug_numbered_job, place);
    place->sink = sink;
    const int reached = plan.listening;
    place->dap = EMBED_CALL(launch_adapter, DebugLaunchCtx, .place = place, .root = args->root, .plan = &plan,
                            .err_msg = err_msg);
    if (place->dap == NULL)
    {
        cli_debug_run(debug_unplaced_job, place);
        return 0;
    }
    // the session's start, read out of its stored cell into a tree of this call, given back once the call sends the
    // launch
    Json start;
    if (!EMBED_CALL(json_tree_stored.json_pinned, JsonTreeStoredCfg, .stored_read = &place->start, .json = &start))
    {
        mmgr_line_put(err_msg, command_line_message("debug-launch.cannot-read-start-session"));
        return EMBED_CALL(launch_fail, DebugLaunchCtx, .place = place, .plan = &plan, .err_msg = err_msg);
    }
    CliDebugAnswer *const answer = cli_debug_answer_alloc();
    mmgr_line_put(&answer->args.line, "{\"clientID\":\"orior\",\"clientName\":\"orior\",\"adapterID\":");
    const char *const adapter_program =
        EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = &start,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &start,
                                      .object = plan.spec, .name = "program"),
                   .fallback = "");
    char adapter_id[PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){
        .dst = adapter_id,
        .src = adapter_program,
        .bytes = cellul.len(&(CatenaFinitaCfg){.src = adapter_program, .cap = sizeof(adapter_id) - 1u}) + 1u});
    adapter_id[sizeof(adapter_id) - 1u] = '\0';
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &answer->args.line,
               .text_bytes = (const unsigned char *)adapter_id,
               .length = cellul.len(&(CatenaFinitaCfg){.src = adapter_id, .cap = POOL_BYTES}));
    mmgr_line_put(&answer->args.line, ",\"locale\":\"en\",\"linesStartAt1\":true,\"columnsStartAt1\":true,"
                                      "\"pathFormat\":\"path\",\"supportsVariableType\":true,"
                                      "\"supportsRunInTerminalRequest\":false,\"supportsMemoryReferences\":true,"
                                      "\"supportsStartDebuggingRequest\":false}");
    const unsigned long long before = err_msg->at;
    if (!EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx, .session = place,
                    .command = "initialize", .answer = answer,
                    .wait = reached ? CLI_DEBUG_REQUEST_TIMEOUT_MS : CLI_DEBUG_STARTING, .err_msg = err_msg))
    {
        EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
        if (reached)
        {
            // an adapter that already listens answers at once. One that took the connection and stays silent serves
            // another client
            err_msg->at = before;
            command_line_message_put(&(MessageCfg){.id = "debug-launch.accepted-connection-did-not",
                                                   .out = err_msg,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){plan.name},
                                                   .count = 1u});
        }
        g_platform_guard->buf_release(start.node, g_debug_owner);
        return EMBED_CALL(launch_fail, DebugLaunchCtx, .place = place, .plan = &plan, .err_msg = err_msg);
    }
    CliDebugInfo info;
    EMBED_CALL(launch_info, DebugLaunchCtx, .position_read = place, .plan = &plan, .answer = answer, .json = args->json,
               .options = args->options, .info = &info);
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
    // an adapter that reports that it is ready before the launch, as gdb does, runs the program as the launch comes.
    // The call sets its breakpoints first, and each binds as the program loads. The others report it once the launch is
    // under way
    const int early =
        EMBED_CALL(launch_initialized_within, DebugLaunchCtx, .place = place, .milliseconds = CLI_DEBUG_EARLY);
    if (early)
    {
        EMBED_CALL(launch_configure, DebugLaunchCtx, .place = place, .root = args->root, .json = args->json,
                   .options = args->options, .info_read = &info);
    }
    // the launch's arguments on a line grown to them, ended once sent
    PlatformText arguments;
    platform_text_begun(&arguments, CLI_DEBUG_ARGS, platform_place_g_debug_owner, PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = &start, .node = plan.arguments,
               .out = &arguments.line, .indent = 0u, .sorted = 0);
    unsigned long long seq = 0ULL;
    const int sent = mmgr_line_ok(&arguments.line) &&
                     EMBED_CALL(dap_err_msg_command.send, DapErrMsgCommandCfg, .dap = place->dap,
                                .command = plan.request, .arguments = arguments.cell,
                                .length = platform_text_size(&arguments), .seq_pointer = &seq, .err_msg = err_msg);
    platform_text_ended(&arguments);
    g_platform_guard->buf_release(start.node, g_debug_owner);
    if (!sent)
    {
        return EMBED_CALL(launch_fail, DebugLaunchCtx, .place = place, .plan = &plan, .err_msg = err_msg);
    }
    if (!early)
    {
        if (!EMBED_CALL(launch_initialized_within, DebugLaunchCtx, .place = place, .milliseconds = CLI_DEBUG_STARTING))
        {
            if (EMBED_CALL(dap_err_msg_command_seq.answer, DapErrMsgCommandSeqCfg, .dap = place->dap, .seq = seq,
                           .err_msg = err_msg) != 0)
            {
                command_line_message_put(&(MessageCfg){.id = "debug-launch.did-not-report-ready",
                                                       .out = err_msg,
                                                       .names = (const char *const[]){"adapter_id"},
                                                       .values = (const char *const[]){adapter_id},
                                                       .count = 1u});
            }
            return EMBED_CALL(launch_fail, DebugLaunchCtx, .place = place, .plan = &plan, .err_msg = err_msg);
        }
        EMBED_CALL(launch_configure, DebugLaunchCtx, .place = place, .root = args->root, .json = args->json,
                   .options = args->options, .info_read = &info);
    }
    CliDebugAnswer *const done = cli_debug_answer_alloc();
    const int configured = EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx,
                                      .session = place, .command = "configurationDone", .answer = done,
                                      .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS, .err_msg = err_msg);
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = done);
    if (!configured)
    {
        return EMBED_CALL(launch_fail, DebugLaunchCtx, .place = place, .plan = &plan, .err_msg = err_msg);
    }
    LspAnswer launched;
    if (!EMBED_CALL(dap_err_msg_command_seq.wait, DapErrMsgCommandSeqCfg, .dap = place->dap, .command = plan.request,
                    .seq = seq, .wait = CLI_DEBUG_STARTING, .answer = &launched, .err_msg = err_msg))
    {
        return EMBED_CALL(launch_fail, DebugLaunchCtx, .place = place, .plan = &plan, .err_msg = err_msg);
    }
    g_platform_guard->buf_release(launched.message, g_debug_owner);
    const unsigned long long pid = EMBED_ATOMIC_LOAD(&place->pid);
    if (!info.has_process && (pid != 0ULL))
    {
        info.has_process = 1;
        // a process's number retains its low 32 bits, as the systems' numbers are
        info.process = (unsigned int)(pid & 0xffffffffULL);
    }
    CliDebugListing listing = {place, &info};
    memor.cpy(&(MemoriaCfg){.dst = place->program,
                            .src = adapter_id,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = adapter_id, .cap = POOL_BYTES}) + 1u});
    cli_debug_run(debug_listed_job, &listing);
    EMBED_CALL(cli_debug_info_internal.info_write, CliDebugInfoCtx, .info = &info, .out = args->out);
    return 1;
}

// An adapter's events as a session receives them: its readiness, the process that it debugs, and a
// stop, which ends a step across. Also a stop at a breakpoint that the reader did not place, reported as the stop of a
// data breakpoint, which it is. Then each event passed on with the session's number

// The start of the clear of a step across: the session, and whether a clear starts
typedef struct
{
    CliDebugSession *session;
    int clears;
} CliDebugClearing;

// The end of the clear of a step across, as a job of the sessions. The clear's use goes back, and the place goes
// free where nothing else holds it
static void across_cleared_job(void *context)
{
    // Explicit cast reads the context as the session that the clear is of
    CliDebugSession *const session = (CliDebugSession *)context;
    session->clearing = 0;
    session->users -= 1u;
    if (!session->list_entries && session->adapter_ended && (session->users == 0u))
    {
        EMBED_CALL(cli_debug_session_err_msg_internal.lists_released, CliDebugSessionErrMsgCtx, .session = session);
        json_stored_release(&(JsonStoredCfg){.stored = &session->start});
        session->reserved = 0;
    }
}

// The start of the clear of a step across, as a job of the sessions: 1 where a clear starts, its use taken
static void across_clearing_job(void *context)
{
    // Explicit cast reads the context as the session and whether its clear starts
    CliDebugClearing *const clearing = (CliDebugClearing *)context;
    CliDebugSession *const session = clearing->session;
    clearing->clears = session->has_across && !session->clearing;
    if (clearing->clears)
    {
        session->has_across = 0;
        session->cleared = session->across;
        session->clearing = 1;
        session->users += 1u;
    }
}

// The last event of an adapter, as a job of the sessions: the place goes free once nothing else uses it
static void adapter_ended_job(void *context)
{
    // Explicit cast reads the context as the session whose adapter ended
    CliDebugSession *const session = (CliDebugSession *)context;
    session->adapter_ended = 1;
    if (!session->list_entries && (session->users == 0u))
    {
        EMBED_CALL(cli_debug_session_err_msg_internal.lists_released, CliDebugSessionErrMsgCtx, .session = session);
        json_stored_release(&(JsonStoredCfg){.stored = &session->start});
        session->reserved = 0;
    }
}

// The breakpoints a step across set on the native session taken away, on a thread of their own. No caller waits for
// the thread, and the request works in cells of the pool. Thus it holds a pass of the pool, and
// CLI_DEBUG_REQUEST_TIMEOUT_MS bounds the wait of a close. Where the pool closed first, the process ends
static void step_across_clear(void *context)
{
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    CliDebugSession *const session = (CliDebugSession *)context;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliDebugSession *const native = EMBED_CALL(cli_debug_err_msg_id_internal.take, CliDebugErrMsgIdCtx,
                                               .id = session->cleared, .err_msg = &err_msg);
    if (native != NULL)
    {
        CliDebugAnswer *const answer = cli_debug_answer_alloc();
        mmgr_line_put(&answer->args.line,
                      "{\"expression\":\"`breakpoint delete --force " CLI_DEBUG_ACROSS "\",\"context\":\"repl\"}");
        (void)EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx, .session = native,
                         .command = "evaluate", .answer = answer, .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS,
                         .err_msg = &err_msg);
        EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = native);
    }
    cli_debug_run(across_cleared_job, session);
    platform_pool_pass_left(&pass);
}

typedef struct
{
    CliDebugSession *session;
    Json *json;
    unsigned int root;
    VerbaLinea *out;
    const char *body;
    unsigned long long size;
} DebugEventsCtx;
// a stop read into `json` at `root`, reported as a data breakpoint's stop. That is where the session's data breakpoints
// are lldb's watchpoints, and the stop is at a breakpoint none of whose numbers the reader placed. 1 with it written
// into `out`, or 0 where the call reports it as it came
EMBED_INLINE int stop_rewritten_run(const DebugEventsCtx *args)
{
    Json *json = args->json;
    VerbaLinea *out = args->out;
    const char *const reason = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                          .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                             .json_read = json, .object = args->root, .name = "reason"),
                                          .length_pointer = NULL);
    const int watching = (int)EMBED_ATOMIC_LOAD(&args->session->watching);
    if ((args->root == JSON_NONE) || (reason == NULL) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = reason, .other = "breakpoint", .cap = POOL_BYTES})) || !watching)
    {
        return 0;
    }
    const unsigned int hit = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                        .object = args->root, .name = "hitBreakpointIds");
    int any = 0;
    int positioned = 0;
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                          .array = hit, .index = at) != JSON_NONE;
         at += 1u)
    {
        long long number = 0LL;
        if (!EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = json,
                        .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                           .array = hit, .index = at),
                        .value = &number))
        {
            continue;
        }
        any = 1;
        for (unsigned int one = 0u; !positioned && (one < args->session->positioned_count); one += 1u)
        {
            long long placed = 0LL;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->session->positioned_cell,
                                    .offset = (unsigned long long)one * sizeof(placed),
                                    .dst = &placed,
                                    .bytes = sizeof(placed)});
            positioned = placed == number;
        }
    }
    if (!any || positioned)
    {
        return 0;
    }
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = json, .object = args->root,
               .name = "reason",
               .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg, .json = json,
                                   .text = "data breakpoint", .length = 15ULL));
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = json, .object = args->root,
               .name = "description",
               .value =
                   EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg, .json = json,
                              .text = command_line_message("debug-events.data-changed"),
                              .length = cellul.len(&(CatenaFinitaCfg){
                                  .src = command_line_message("debug-events.data-changed"), .cap = ERR_MSG_MAX_LEN})));
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = args->root, .out = out,
               .indent = 0u, .sorted = 0);
    // The members written again add `data breakpoint` and the catalog's description, 12 bytes in en.json. The tree and
    // the line have CLI_DEBUG_EVENT_MORE_TEXT bytes and CLI_DEBUG_EVENT_MORE_NODES nodes over the body for them. The
    // compact write grows past the body by those members alone
    return !json->full && mmgr_line_ok(out); // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
}

// One call of stop_rewritten as a job of the sessions: its arguments, and its result as the job ends
typedef struct
{
    const DebugEventsCtx *args;
    int result;
} CliSessionsJobStopRewritten;

// the job of stop_rewritten, run by the thread that holds the claim of the sessions
static void stop_rewritten_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliSessionsJobStopRewritten *const call = (CliSessionsJobStopRewritten *)context;
    call->result = stop_rewritten_run(call->args);
}

EMBED_INLINE int stop_rewritten(const DebugEventsCtx *args)
{
    CliSessionsJobStopRewritten call = {args, 0};
    cli_debug_run(stop_rewritten_job, &call);
    return call.result;
}

// a stop's body reported as a data breakpoint's stop, as stop_rewritten reports it. The call reads the body into a tree
// taken to its size and given back. 1 with the body written into `out`, or 0 where the call reports it as it came
EMBED_INLINE int data_stop_rewritten(const DebugEventsCtx *args)
{
    unsigned long long size = args->size;
    Json json = {0};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json, .text = args->body,
                   .size = size, .nodes_more = CLI_DEBUG_EVENT_MORE_NODES, .text_more = CLI_DEBUG_EVENT_MORE_TEXT,
                   .err_msg = &err_msg, .owner = g_debug_owner);
    const int written = EMBED_CALL(stop_rewritten, DebugEventsCtx, .session = args->session, .json = &json,
                                   .root = root, .out = args->out);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json), .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return written;
}

static void cli_debug_event(void *context, const char *event, const char *body, unsigned long long size)
{
    CliDebugSession *const session = (CliDebugSession *)context;
    if (cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "initialized", .cap = POOL_BYTES}))
    {
        EMBED_ATOMIC_STORE(&session->initialized, 1u);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_cli_debug.wake);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "process", .cap = POOL_BYTES}))
    {
        Json json = {0};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        unsigned long long pid = 0ULL;
        const unsigned int root =
            EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json, .text = body,
                       .size = size, .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_debug_owner);
        if (EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                       .json = &json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = root, .name = "systemProcessId"),
                       .value_u64s = &pid))
        {
            EMBED_ATOMIC_STORE(&session->pid, pid);
        }
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json), .node_json_node_pointer = NULL,
                   .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "stopped", .cap = POOL_BYTES}))
    {
        // a stop ends a step across, and its breakpoints go
        CliDebugClearing clearing = {session, 0};
        cli_debug_run(across_clearing_job, &clearing);
        const int clears = clearing.clears;
        if (clears)
        {
            session->clearer = (Thread){step_across_clear, session};
        }
        if (clears && !EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &session->clearer))
        {
            step_across_clear(session);
        }
    }
    // a stop rewritten is the body with two members written again, in a cell of the body's size and some over
    const int stopped = cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "stopped", .cap = POOL_BYTES});
    const unsigned long long rewritten_capacity = stopped ? (size + CLI_DEBUG_EVENT_MORE_TEXT) : 0ULL;
    char *const rewritten_cell =
        stopped ? g_platform_guard->temporary_buf_alloc(rewritten_capacity, g_debug_owner) : NULL;
    VerbaLinea rewritten_body = mmgr_line_over(rewritten_cell, rewritten_capacity);
    const int rewritten = stopped && EMBED_CALL(data_stop_rewritten, DebugEventsCtx, .session = session, .body = body,
                                                .size = size, .out = &rewritten_body);
    EMBED_CALL(session->sink.emit, DebugEventCfg, .context = session->sink.context, .session = session->info.id,
               .event = event, .body = rewritten ? rewritten_body.out : body,
               .size = rewritten ? rewritten_body.at : size);
    g_platform_guard->buf_release(rewritten_body.out, g_debug_owner);
    if (cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "adapterStopped", .cap = POOL_BYTES}))
    {
        // the adapter's last event: the call can free its place once nothing else uses it
        cli_debug_run(adapter_ended_job, session);
    }
}

// What a session asks about its stopped program. That is the exceptions that it stops on, and the one
// that it stopped on. Also its threads and their stacks, the scopes and variables of a frame, and what an expression
// comes to. Then a recorded run's history of a name, and a step gone to. Last, the memory and the instructions at an
// address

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

// session `id` taken and a request's capacity with it: the capacity, or NULL with why given
EMBED_INLINE CliDebugAnswer *requests_begin(const DebugRequestsCtx *args)
{
    unsigned long long id = args->id;
    CliDebugSession **session = args->session_pointer;
    VerbaLinea *err_msg = args->err_msg;
    *session = EMBED_CALL(cli_debug_err_msg_id_internal.take, CliDebugErrMsgIdCtx, .id = id, .err_msg = err_msg);
    return (*session != NULL) ? cli_debug_answer_alloc() : NULL;
}

// the request sent to the session taken and the session let go where it failed: 1, or 0 with why given
EMBED_INLINE int requests_send(const DebugRequestsCtx *args)
{
    CliDebugSession *session = args->session;
    const char *command = args->command;
    CliDebugAnswer *answer = args->answer;
    VerbaLinea *err_msg = args->err_msg;
    if (!EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx, .session = session,
                    .command = command, .answer = answer, .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS, .err_msg = err_msg))
    {
        EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = session);
        return 0;
    }
    return 1;
}

// the request's capacity and the session let go
EMBED_INLINE int requests_finish(const DebugRequestsCtx *args)
{
    CliDebugSession *session = args->session;
    CliDebugAnswer *answer = args->answer;
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
    EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = session);
    return 1;
}

// a string member of a node written as JSON, `fallback` where it is none, or null where `fallback` is NULL
EMBED_INLINE void requests_text(const DebugRequestsCtx *args)
{
    const Json *json = args->json;
    unsigned int node = args->node;
    const char *name = args->name;
    VerbaLinea *out = args->out;
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = node, .name = name),
                                        .length_pointer = &length);
    if ((text == NULL) && (args->fallback == NULL))
    {
        mmgr_line_put(out, "null");
        return;
    }
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = out,
               .text_bytes = (const unsigned char *)((text != NULL) ? text : args->fallback),
               .length =
                   (text != NULL) ? length : cellul.len(&(CatenaFinitaCfg){.src = args->fallback, .cap = POOL_BYTES}));
}

// a signed member of a node written, 0 where it is none
EMBED_INLINE void requests_sign(const DebugRequestsCtx *args)
{
    const Json *json = args->json;
    unsigned int node = args->node;
    const char *name = args->name;
    long long value = 0LL;
    (void)EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = json,
                     .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                        .object = node, .name = name),
                     .value = &value);
    mmgr_line_decimal_signed(args->out, value);
}

// a line counted from 1 written counted from 0, `fallback` where it is none, its low 32 bits retained as the window's
EMBED_INLINE void requests_line(const DebugRequestsCtx *args)
{
    const Json *json = args->json;
    unsigned int node = args->node;
    const char *name = args->name;
    unsigned long long line = args->fallback_u64;
    (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                     .json = json,
                     .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                        .object = node, .name = name),
                     .value_u64s = &line);
    mmgr_line_decimal(args->out, ((line > 0ULL) ? line - 1ULL : 0ULL) & 0xffffffffULL, 1u);
}

// a path written by `named`, or as it came where the caller gives none
EMBED_INLINE void requests_path(const DebugRequestsCtx *args)
{
    VerbaLinea *out = args->out;
    if (args->named != NULL)
    {
        EMBED_CALL(args->named, DebugPathWrittenCfg, .context = args->context, .path = args->path, .out = out);
        return;
    }
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = out,
               .text_bytes = (const unsigned char *)args->path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}));
}

// a variable that an adapter wrote, its name `name` where the caller gives that
EMBED_INLINE void requests_variable(const DebugRequestsCtx *args)
{
    const Json *json = args->json;
    const char *name = args->name;
    VerbaLinea *out = args->out;
    mmgr_line_put(out, "{\"name\":");
    if (name != NULL)
    {
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = out,
                   .text_bytes = (const unsigned char *)name,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
    }
    else
    {
        EMBED_CALL(requests_text, DebugRequestsCtx, .json = json, .node = args->one, .name = "name", .fallback = "",
                   .out = out);
    }
    mmgr_line_put(out, ",\"value\":");
    const int has_value = (EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                         .json_read = json, .object = args->one, .name = "value"),
                                      .length_pointer = NULL) != NULL);
    EMBED_CALL(requests_text, DebugRequestsCtx, .json = json, .node = args->one, .name = has_value ? "value" : "result",
               .fallback = "", .out = out);
    mmgr_line_put(out, ",\"type\":");
    EMBED_CALL(requests_text, DebugRequestsCtx, .json = json, .node = args->one, .name = "type", .fallback = "",
               .out = out);
    mmgr_line_put(out, ",\"reference\":");
    EMBED_CALL(requests_sign, DebugRequestsCtx, .json = json, .node = args->one, .name = "variablesReference",
               .out = out);
    mmgr_line_put(out, ",\"memory\":");
    EMBED_CALL(requests_text, DebugRequestsCtx, .json = json, .node = args->one, .name = "memoryReference",
               .fallback = NULL, .out = out);
    mmgr_line_ch(out, '}');
}

int debug_exceptions(const DebugJsonCfg *args)
{
    unsigned int on = args->on;
    CliDebugSession *session = NULL;
    CliDebugAnswer *const answer = EMBED_CALL(requests_begin, DebugRequestsCtx, .id = args->id,
                                              .session_pointer = &session, .err_msg = args->err_msg);
    if (answer == NULL)
    {
        return 0;
    }
    mmgr_line_put(&answer->args.line, "{\"filters\":[");
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                          .json_read = args->json, .array = on, .index = at) != JSON_NONE;
         at += 1u)
    {
        mmgr_line_put(&answer->args.line, (at > 0u) ? "," : "");
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                                      .array = on, .index = at),
                   .out = &answer->args.line, .indent = 0u, .sorted = 0);
    }
    mmgr_line_put(&answer->args.line, "]}");
    if (!EMBED_CALL(requests_send, DebugRequestsCtx, .session = session, .command = "setExceptionBreakpoints",
                    .answer = answer, .err_msg = args->err_msg))
    {
        return 0;
    }
    for (unsigned int at = 0u; at < session->info.filter_count; at += 1u)
    {
        CliDebugFilter *const filter = &session->info.filters[at];
        filter->on = 0;
        for (unsigned int one = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                               .json_read = args->json, .array = on, .index = one) != JSON_NONE;
             one += 1u)
        {
            const char *const named =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                              .json_read = args->json, .array = on, .index = one),
                           .length_pointer = NULL);
            filter->on = filter->on ||
                         ((named != NULL) &&
                          (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = filter->filter, .cap = POOL_BYTES})));
        }
    }
    mmgr_line_put(args->out, "null");
    return EMBED_CALL(requests_finish, DebugRequestsCtx, .session = session, .answer = answer);
}

int debug_raise(const DebugOutErrMsgIdThreadHowCfg *args)
{
    CliDebugSession *session = NULL;
    CliDebugAnswer *const answer = EMBED_CALL(requests_begin, DebugRequestsCtx, .id = args->id,
                                              .session_pointer = &session, .err_msg = args->err_msg);
    if (answer == NULL)
    {
        return 0;
    }
    mmgr_line_put(&answer->args.line, "{\"threadId\":");
    mmgr_line_decimal_signed(&answer->args.line, args->thread);
    mmgr_line_ch(&answer->args.line, '}');
    if (!EMBED_CALL(requests_send, DebugRequestsCtx, .session = session, .command = "exceptionInfo", .answer = answer,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    const Json *const reply = &answer->json;
    mmgr_line_put(args->out, "{\"id\":");
    EMBED_CALL(requests_text, DebugRequestsCtx, .json = reply, .node = answer->root, .name = "exceptionId",
               .fallback = "", .out = args->out);
    mmgr_line_put(args->out, ",\"description\":");
    EMBED_CALL(requests_text, DebugRequestsCtx, .json = reply, .node = answer->root, .name = "description",
               .fallback = "", .out = args->out);
    mmgr_line_put(args->out, ",\"stack\":");
    EMBED_CALL(requests_text, DebugRequestsCtx, .json = reply,
               .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                  .object = answer->root, .name = "details"),
               .name = "stackTrace", .fallback = "", .out = args->out);
    mmgr_line_ch(args->out, '}');
    return EMBED_CALL(requests_finish, DebugRequestsCtx, .session = session, .answer = answer);
}

int debug_threads(const DebugOutErrMsgIdStepCfg *args)
{
    CliDebugSession *session = NULL;
    CliDebugAnswer *const answer = EMBED_CALL(requests_begin, DebugRequestsCtx, .id = args->id,
                                              .session_pointer = &session, .err_msg = args->err_msg);
    if ((answer == NULL) || !EMBED_CALL(requests_send, DebugRequestsCtx, .session = session, .command = "threads",
                                        .answer = answer, .err_msg = args->err_msg))
    {
        return 0;
    }
    const Json *const reply = &answer->json;
    const unsigned int threads = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                            .object = answer->root, .name = "threads");
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                          .array = threads, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                            .array = threads, .index = at);
        mmgr_line_put(args->out, (at > 0u) ? ",{\"id\":" : "{\"id\":");
        EMBED_CALL(requests_sign, DebugRequestsCtx, .json = reply, .node = one, .name = "id", .out = args->out);
        mmgr_line_put(args->out, ",\"name\":");
        EMBED_CALL(requests_text, DebugRequestsCtx, .json = reply, .node = one, .name = "name", .fallback = "",
                   .out = args->out);
        mmgr_line_ch(args->out, '}');
    }
    mmgr_line_ch(args->out, ']');
    return EMBED_CALL(requests_finish, DebugRequestsCtx, .session = session, .answer = answer);
}

int debug_stack(const DebugOutErrMsgIdThreadCfg *args)
{
    CliDebugSession *session = NULL;
    CliDebugAnswer *const answer = EMBED_CALL(requests_begin, DebugRequestsCtx, .id = args->id,
                                              .session_pointer = &session, .err_msg = args->err_msg);
    if (answer == NULL)
    {
        return 0;
    }
    mmgr_line_put(&answer->args.line, "{\"threadId\":");
    mmgr_line_decimal_signed(&answer->args.line, args->thread);
    mmgr_line_put(&answer->args.line, ",\"startFrame\":0,\"levels\":200}");
    if (!EMBED_CALL(requests_send, DebugRequestsCtx, .session = session, .command = "stackTrace", .answer = answer,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    const Json *const reply = &answer->json;
    const unsigned int frames = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                           .object = answer->root, .name = "stackFrames");
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                          .array = frames, .index = at) != JSON_NONE;
         at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? "," : "");
        EMBED_CALL(cli_debug_out_internal.frame_write, CliDebugOutCtx, .json = reply,
                   .frame = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                       .array = frames, .index = at),
                   .named = args->named, .context = args->context, .out = args->out);
    }
    mmgr_line_ch(args->out, ']');
    return EMBED_CALL(requests_finish, DebugRequestsCtx, .session = session, .answer = answer);
}

static void cli_debug_frame_write(const CliDebugOutCtx *args)
{
    const char *const path = EMBED_CALL(
        json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                           .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                .json_read = args->json, .object = args->frame, .name = "source"),
                           .name = "path"),
        .length_pointer = NULL);
    mmgr_line_put(args->out, "{\"id\":");
    EMBED_CALL(requests_sign, DebugRequestsCtx, .json = args->json, .node = args->frame, .name = "id",
               .out = args->out);
    mmgr_line_put(args->out, ",\"name\":");
    EMBED_CALL(requests_text, DebugRequestsCtx, .json = args->json, .node = args->frame, .name = "name", .fallback = "",
               .out = args->out);
    mmgr_line_put(args->out, ",\"path\":");
    if (path != NULL)
    {
        EMBED_CALL(requests_path, DebugRequestsCtx, .named = args->named, .context = args->context, .path = path,
                   .out = args->out);
    }
    else
    {
        mmgr_line_put(args->out, "null");
    }
    mmgr_line_put(args->out, ",\"line\":");
    EMBED_CALL(requests_line, DebugRequestsCtx, .json = args->json, .node = args->frame, .name = "line",
               .fallback_u64 = 1ULL, .out = args->out);
    mmgr_line_put(args->out, ",\"col\":");
    EMBED_CALL(requests_line, DebugRequestsCtx, .json = args->json, .node = args->frame, .name = "column",
               .fallback_u64 = 1ULL, .out = args->out);
    mmgr_line_put(args->out, ",\"ip\":");
    EMBED_CALL(requests_text, DebugRequestsCtx, .json = args->json, .node = args->frame,
               .name = "instructionPointerReference", .fallback = NULL, .out = args->out);
    mmgr_line_ch(args->out, '}');
}

int debug_scopes(const DebugOutErrMsgCfg *args)
{
    CliDebugSession *session = NULL;
    CliDebugAnswer *const answer = EMBED_CALL(requests_begin, DebugRequestsCtx, .id = args->id,
                                              .session_pointer = &session, .err_msg = args->err_msg);
    if (answer == NULL)
    {
        return 0;
    }
    mmgr_line_put(&answer->args.line, "{\"frameId\":");
    mmgr_line_decimal_signed(&answer->args.line, args->frame);
    mmgr_line_ch(&answer->args.line, '}');
    if (!EMBED_CALL(requests_send, DebugRequestsCtx, .session = session, .command = "scopes", .answer = answer,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    const Json *const reply = &answer->json;
    const unsigned int scopes = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                           .object = answer->root, .name = "scopes");
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                          .array = scopes, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                            .array = scopes, .index = at);
        mmgr_line_put(args->out, (at > 0u) ? ",{\"name\":" : "{\"name\":");
        EMBED_CALL(requests_text, DebugRequestsCtx, .json = reply, .node = one, .name = "name", .fallback = "",
                   .out = args->out);
        mmgr_line_put(args->out, ",\"reference\":");
        EMBED_CALL(requests_sign, DebugRequestsCtx, .json = reply, .node = one, .name = "variablesReference",
                   .out = args->out);
        mmgr_line_put(args->out, EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                                            .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                               .json_read = reply, .object = one, .name = "expensive"))
                                     ? ",\"expensive\":true}"
                                     : ",\"expensive\":false}");
    }
    mmgr_line_ch(args->out, ']');
    return EMBED_CALL(requests_finish, DebugRequestsCtx, .session = session, .answer = answer);
}

int debug_variables(const DebugOutCfg *args)
{
    CliDebugSession *session = NULL;
    CliDebugAnswer *const answer = EMBED_CALL(requests_begin, DebugRequestsCtx, .id = args->id,
                                              .session_pointer = &session, .err_msg = args->err_msg);
    if (answer == NULL)
    {
        return 0;
    }
    mmgr_line_put(&answer->args.line, "{\"variablesReference\":");
    mmgr_line_decimal_signed(&answer->args.line, args->reference);
    mmgr_line_ch(&answer->args.line, '}');
    if (!EMBED_CALL(requests_send, DebugRequestsCtx, .session = session, .command = "variables", .answer = answer,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    const Json *const reply = &answer->json;
    const unsigned int variables = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                              .object = answer->root, .name = "variables");
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                          .array = variables, .index = at) != JSON_NONE;
         at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? "," : "");
        EMBED_CALL(requests_variable, DebugRequestsCtx, .json = reply,
                   .one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                     .array = variables, .index = at),
                   .name = NULL, .out = args->out);
    }
    mmgr_line_ch(args->out, ']');
    return EMBED_CALL(requests_finish, DebugRequestsCtx, .session = session, .answer = answer);
}

int debug_evaluate(const DebugOutErrMsgCfg *args)
{
    CliDebugSession *session = NULL;
    CliDebugAnswer *const answer = EMBED_CALL(requests_begin, DebugRequestsCtx, .id = args->id,
                                              .session_pointer = &session, .err_msg = args->err_msg);
    if (answer == NULL)
    {
        return 0;
    }
    // with no frame chosen, the call leaves out the frame, which an adapter takes as its global scope
    mmgr_line_put(&answer->args.line, "{\"expression\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &answer->args.line,
               .text_bytes = (const unsigned char *)args->expression,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->expression, .cap = POOL_BYTES}));
    mmgr_line_put(&answer->args.line, ",\"context\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &answer->args.line,
               .text_bytes = (const unsigned char *)args->context_text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->context_text, .cap = POOL_BYTES}));
    if (args->has_frame)
    {
        mmgr_line_put(&answer->args.line, ",\"frameId\":");
        mmgr_line_decimal_signed(&answer->args.line, args->frame);
    }
    mmgr_line_ch(&answer->args.line, '}');
    if (!EMBED_CALL(requests_send, DebugRequestsCtx, .session = session, .command = "evaluate", .answer = answer,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(requests_variable, DebugRequestsCtx, .json = &answer->json, .one = answer->root,
               .name = args->expression, .out = args->out);
    return EMBED_CALL(requests_finish, DebugRequestsCtx, .session = session, .answer = answer);
}

int debug_history(const DebugOutErrMsgIdCfg *args)
{
    CliDebugSession *session = NULL;
    CliDebugAnswer *const answer = EMBED_CALL(requests_begin, DebugRequestsCtx, .id = args->id,
                                              .session_pointer = &session, .err_msg = args->err_msg);
    if (answer == NULL)
    {
        return 0;
    }
    mmgr_line_put(&answer->args.line, "{\"frameId\":");
    mmgr_line_decimal_signed(&answer->args.line, args->frame);
    mmgr_line_put(&answer->args.line, ",\"name\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &answer->args.line,
               .text_bytes = (const unsigned char *)args->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}));
    mmgr_line_ch(&answer->args.line, '}');
    if (!EMBED_CALL(requests_send, DebugRequestsCtx, .session = session, .command = "orior/history", .answer = answer,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    const Json *const reply = &answer->json;
    const unsigned int changes = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                            .object = answer->root, .name = "changes");
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                          .array = changes, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                            .array = changes, .index = at);
        unsigned long long step = 0ULL;
        (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                         .json = reply,
                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                            .object = one, .name = "step"),
                         .value_u64s = &step);
        mmgr_line_put(args->out, (at > 0u) ? ",{\"step\":" : "{\"step\":");
        mmgr_line_decimal(args->out, step, 1u);
        mmgr_line_put(args->out, ",\"line\":");
        EMBED_CALL(requests_line, DebugRequestsCtx, .json = reply, .node = one, .name = "line", .fallback_u64 = 1ULL,
                   .out = args->out);
        mmgr_line_put(args->out, ",\"path\":");
        EMBED_CALL(requests_path, DebugRequestsCtx, .named = args->named, .context = args->context,
                   .path = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx,
                                      .json = reply,
                                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                         .json_read = reply, .object = one, .name = "path"),
                                      .fallback = ""),
                   .out = args->out);
        mmgr_line_put(args->out, ",\"value\":");
        EMBED_CALL(requests_text, DebugRequestsCtx, .json = reply, .node = one, .name = "value", .fallback = NULL,
                   .out = args->out);
        mmgr_line_put(args->out, EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                                            .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                               .json_read = reply, .object = one, .name = "before"))
                                     ? ",\"before\":true}"
                                     : ",\"before\":false}");
    }
    mmgr_line_ch(args->out, ']');
    return EMBED_CALL(requests_finish, DebugRequestsCtx, .session = session, .answer = answer);
}

int debug_debug_goto(const DebugOutErrMsgIdStepCfg *args)
{
    CliDebugSession *session = NULL;
    CliDebugAnswer *const answer = EMBED_CALL(requests_begin, DebugRequestsCtx, .id = args->id,
                                              .session_pointer = &session, .err_msg = args->err_msg);
    if (answer == NULL)
    {
        return 0;
    }
    mmgr_line_put(&answer->args.line, "{\"step\":");
    mmgr_line_decimal(&answer->args.line, args->step, 1u);
    mmgr_line_ch(&answer->args.line, '}');
    if (!EMBED_CALL(requests_send, DebugRequestsCtx, .session = session, .command = "orior/goto", .answer = answer,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    mmgr_line_put(args->out, "null");
    return EMBED_CALL(requests_finish, DebugRequestsCtx, .session = session, .answer = answer);
}

int debug_memory(const DebugOutErrMsgIdReferenceOffsetCfg *args)
{
    CliDebugSession *session = NULL;
    CliDebugAnswer *const answer = EMBED_CALL(requests_begin, DebugRequestsCtx, .id = args->id,
                                              .session_pointer = &session, .err_msg = args->err_msg);
    if (answer == NULL)
    {
        return 0;
    }
    mmgr_line_put(&answer->args.line, "{\"memoryReference\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &answer->args.line,
               .text_bytes = (const unsigned char *)args->reference_text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->reference_text, .cap = POOL_BYTES}));
    mmgr_line_put(&answer->args.line, ",\"offset\":");
    mmgr_line_decimal_signed(&answer->args.line, args->offset);
    mmgr_line_put(&answer->args.line, ",\"count\":");
    mmgr_line_decimal(&answer->args.line, args->count, 1u);
    mmgr_line_ch(&answer->args.line, '}');
    if (!EMBED_CALL(requests_send, DebugRequestsCtx, .session = session, .command = "readMemory", .answer = answer,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    const Json *const reply = &answer->json;
    unsigned long long length = 0ULL;
    const char *const data = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = reply,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = reply, .object = answer->root, .name = "data"),
                                        .length_pointer = &length);
    unsigned long long unreadable = 0ULL;
    (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                     .json = reply,
                     .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                        .object = answer->root, .name = "unreadableBytes"),
                     .value_u64s = &unreadable);
    mmgr_line_put(args->out, "{\"address\":");
    EMBED_CALL(requests_text, DebugRequestsCtx, .json = reply, .node = answer->root, .name = "address",
               .fallback = args->reference_text, .out = args->out);
    mmgr_line_put(args->out, ",\"bytes\":[");
    // the bytes read from memory, in a cell of the max the base64 text decodes to
    const unsigned long long max = ((length / 4ULL) + 1ULL) * 3ULL;
    unsigned char *const decoded = (data != NULL) ? g_platform_guard->temporary_buf_alloc(max, g_debug_owner) : NULL;
    const unsigned long long bytes = (decoded != NULL)
                                         ? EMBED_CALL(cli_debug_text_internal.base64, CliDebugTextCtx, .text = data,
                                                      .size = length, .out_bytes = decoded, .capacity = max)
                                         : 0ULL;
    for (unsigned long long at = 0ULL; at < bytes; at += 1ULL)
    {
        mmgr_line_put(args->out, (at > 0ULL) ? "," : "");
        mmgr_line_decimal(args->out, decoded[at], 1u);
    }
    g_platform_guard->buf_release(decoded, g_debug_owner);
    mmgr_line_put(args->out, "],\"unreadable\":");
    mmgr_line_decimal(args->out, unreadable, 1u);
    mmgr_line_ch(args->out, '}');
    return EMBED_CALL(requests_finish, DebugRequestsCtx, .session = session, .answer = answer);
}

int debug_instructions(const DebugOutErrMsgIdReferenceCfg *args)
{
    CliDebugSession *session = NULL;
    CliDebugAnswer *const answer = EMBED_CALL(requests_begin, DebugRequestsCtx, .id = args->id,
                                              .session_pointer = &session, .err_msg = args->err_msg);
    if (answer == NULL)
    {
        return 0;
    }
    mmgr_line_put(&answer->args.line, "{\"memoryReference\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &answer->args.line,
               .text_bytes = (const unsigned char *)args->reference_text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->reference_text, .cap = POOL_BYTES}));
    mmgr_line_put(&answer->args.line, ",\"instructionOffset\":");
    mmgr_line_decimal_signed(&answer->args.line, args->offset);
    mmgr_line_put(&answer->args.line, ",\"instructionCount\":");
    mmgr_line_decimal_signed(&answer->args.line, args->count_i64);
    mmgr_line_put(&answer->args.line, ",\"resolveSymbols\":true}");
    if (!EMBED_CALL(requests_send, DebugRequestsCtx, .session = session, .command = "disassemble", .answer = answer,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    const Json *const reply = &answer->json;
    const unsigned int instructions = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                                 .object = answer->root, .name = "instructions");
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                          .array = instructions, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                            .array = instructions, .index = at);
        unsigned long long line = 0ULL;
        mmgr_line_put(args->out, (at > 0u) ? ",{\"address\":" : "{\"address\":");
        EMBED_CALL(requests_text, DebugRequestsCtx, .json = reply, .node = one, .name = "address", .fallback = "",
                   .out = args->out);
        mmgr_line_put(args->out, ",\"text\":");
        EMBED_CALL(requests_text, DebugRequestsCtx, .json = reply, .node = one, .name = "instruction", .fallback = "",
                   .out = args->out);
        mmgr_line_put(args->out, ",\"bytes\":");
        EMBED_CALL(requests_text, DebugRequestsCtx, .json = reply, .node = one, .name = "instructionBytes",
                   .fallback = "", .out = args->out);
        mmgr_line_put(args->out, ",\"symbol\":");
        EMBED_CALL(requests_text, DebugRequestsCtx, .json = reply, .node = one, .name = "symbol", .fallback = "",
                   .out = args->out);
        mmgr_line_put(args->out, ",\"line\":");
        if (EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                       .json = reply,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                          .object = one, .name = "line"),
                       .value_u64s = &line))
        {
            mmgr_line_decimal(args->out, ((line > 0ULL) ? line - 1ULL : 0ULL) & 0xffffffffULL, 1u);
        }
        else
        {
            mmgr_line_put(args->out, "null");
        }
        mmgr_line_ch(args->out, '}');
    }
    mmgr_line_ch(args->out, ']');
    return EMBED_CALL(requests_finish, DebugRequestsCtx, .session = session, .answer = answer);
}

// What the requests to an adapter consist of, and what reads them. That is numbers, truths and texts
// read from a tree, and the files that a session takes. Also bytes from base64, and a launch's arguments with their
// names filled in. Last, the arguments that set how the program steps, and breakpoints as the protocol writes them

// the longest pattern that a breakpoint's path matches
#define CLI_DEBUG_FILLED (1u << 16u)

// the spaces that the call trims off a text
static const char s_spaces[] = " \t\n\r\f\v";

int cli_debug_sign(const CliDebugJsonNodeCtx *args)
{
    long long *value = args->value;
    const char *const text = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                        .node = args->node, .type = CFG_JSON_NUMBER)
                                 ? args->json->text + args->json->node[args->node].text
                                 : NULL;
    const unsigned long long length = (text != NULL) ? args->json->node[args->node].length : 0ULL;
    const int negative = (length > 0ULL) && (text[0] == '-');
    const unsigned long long first = negative ? 1ULL : 0ULL;
    unsigned long long whole = 0ULL;
    int read = (length > first) && (length - first <= 19ULL);
    unsigned long long at = first;
    while (read && (at < length))
    {
        // Explicit cast reads the byte as its code point
        read = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]});
        whole = (whole * 10ULL) + (unsigned long long)(text[at] - '0');
        at += 1ULL;
    }
    read = read && (whole <= (negative ? 9223372036854775808ULL : 9223372036854775807ULL));
    // the least number is its own negative's bits, as two's complement writes it
    if (read)
    {
        if (negative)
        {
            *value = (long long)(0ULL - whole);
        }
        else
        {
            *value = (long long)whole;
        }
    }
    else
    {
        *value = 0LL;
    }
    return read;
}

int cli_debug_unsigned(const CliDebugJsonNodeValueU64sCtx *args)
{
    unsigned long long *value = args->value_u64s;
    const char *const text = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                        .node = args->node, .type = CFG_JSON_NUMBER)
                                 ? args->json->text + args->json->node[args->node].text
                                 : NULL;
    const unsigned long long length = (text != NULL) ? args->json->node[args->node].length : 0ULL;
    unsigned long long whole = 0ULL;
    int read = (length > 0ULL) && (length <= 20ULL);
    unsigned long long at = 0ULL;
    while (read && (at < length))
    {
        const unsigned long long digit = (unsigned long long)(text[at] - '0');
        // Explicit cast reads the byte as its code point
        read = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]}) &&
               (whole <= (18446744073709551615ULL - digit) / 10ULL);
        whole = (whole * 10ULL) + digit;
        at += 1ULL;
    }
    *value = read ? whole : 0ULL;
    return read;
}

int cli_debug_true(const CliDebugJsonNodeCtx *args)
{
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = args->node,
                      .type = CFG_JSON_TRUE);
}

const char *cli_debug_text(const CliDebugJsonNodeFallbackCtx *args)
{
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                        .json_read = args->json, .node = args->node, .length_pointer = NULL);
    return (text != NULL) ? text : args->fallback;
}

typedef struct
{
    const char *text;
    const char *ending;
    unsigned long long length;
    const char *const *names;
    const char *const *withs;
    unsigned int count;
    unsigned long long *size;
    unsigned long long *value;
    Json *to;
    const Json *json;
    unsigned int from;
    int numbered;
    unsigned long long *length_pointer;
    const char *one;
    const char *mark;
    unsigned long long mark_size;
    unsigned long long size_value;
} DebugArgumentsCtx;
// whether `text` ends with `ending`, case aside
EMBED_INLINE int arguments_ends_with(const DebugArgumentsCtx *args)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES});
    const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = args->ending, .cap = POOL_BYTES});
    for (embed_word at = 0u; (size <= length) && (at < size); at += 1u)
    {
        char one = args->text[length - size + at];
        // Explicit cast reads the byte as its code point
        one = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)one});
        if (one != args->ending[at])
        {
            return 0;
        }
    }
    return size <= length;
}

static int cli_debug_allocs(const CliDebugFileCtx *args)
{
    const int python = EMBED_CALL(arguments_ends_with, DebugArgumentsCtx, .text = args->file, .ending = ".py") ||
                       EMBED_CALL(arguments_ends_with, DebugArgumentsCtx, .text = args->file, .ending = ".pyw");
    return (cellul.eq(&(CatenaFinitaCfg){.src = args->language, .other = "python", .cap = POOL_BYTES})) == python;
}

static unsigned long long cli_debug_base64(const CliDebugTextCtx *args)
{
    unsigned long long count = 0ULL;
    unsigned int accum = 0u;
    unsigned int bits = 0u;
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        const char one = args->text[at];
        int value;
        // Explicit cast reads the byte as its code point
        if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)one}))
        {
            value = one - 'A';
        }
        // Explicit cast reads the byte as its code point
        else if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)one}))
        {
            value = one - 'a' + 26;
        }
        // Explicit cast reads the byte as its code point
        else if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)one}))
        {
            value = one - '0' + 52;
        }
        else if ((one == '+') || (one == '-'))
        {
            value = 62;
        }
        else if ((one == '/') || (one == '_'))
        {
            value = 63;
        }
        else
        {
            value = -1;
        }
        if (value < 0)
        {
            continue;
        }
        accum = (accum << 6u) | (unsigned int)value;
        bits += 6u;
        if (bits >= 8u)
        {
            bits -= 8u;
            if (count < args->capacity)
            {
                args->out_bytes[count] = (unsigned char)((accum >> bits) & 0xffu);
                count += 1ULL;
            }
            accum &= (1u << bits) - 1u;
        }
    }
    return count;
}

// how many times `mark`, `mark_size` bytes, occurs in `size` bytes of `text`, each occurrence past the one before
EMBED_INLINE unsigned long long arguments_marks_counted(const DebugArgumentsCtx *args)
{
    unsigned long long count = 0ULL;
    for (unsigned long long at = 0ULL; at + args->mark_size <= args->size_value;)
    {
        const int marked =
            memor.cmp(&(MemoriaCfg){.src = args->text + at, .other = args->mark, .bytes = args->mark_size}) == 0;
        count += marked ? 1ULL : 0ULL;
        at += marked ? args->mark_size : 1ULL;
    }
    return count;
}

// a string filled in: each "{name}" of `names` replaced by its `withs`, one name after another. Each pass goes into a
// cell of the temporary tier, with the size of its text. The filled text, `size` bytes, in a cell that the caller gives
// back. Or NULL where the cells cannot hold a pass
EMBED_INLINE char *arguments_string_fill(const DebugArgumentsCtx *args)
{
    unsigned long long *size = args->size;
    char *was = g_platform_guard->temporary_buf_alloc(args->length + 1ULL, g_debug_owner);
    if (was == NULL)
    {
        return NULL;
    }
    memor.cpy(&(MemoriaCfg){.dst = was, .src = args->text, .bytes = (embed_word)args->length});
    unsigned long long at_end = args->length;
    was[at_end] = '\0';
    for (unsigned int one = 0u; one < args->count; one += 1u)
    {
        char mark[NAME_MAX_LEN];
        VerbaLinea marked = {mark, sizeof(mark), 0ULL};
        mmgr_line_ch(&marked, '{');
        mmgr_line_put(&marked, args->names[one]);
        mmgr_line_ch(&marked, '}');
        const unsigned long long mark_size = marked.at;
        const unsigned long long with_size = cellul.len(&(CatenaFinitaCfg){.src = args->withs[one], .cap = POOL_BYTES});
        const unsigned long long marks = EMBED_CALL(arguments_marks_counted, DebugArgumentsCtx, .text = was,
                                                    .size_value = at_end, .mark = mark, .mark_size = mark_size);
        // the pass's text: the marks' bytes out, their replacements in, and the end's 0
        const unsigned long long bytes = at_end - (marks * mark_size) + (marks * with_size) + 1ULL;
        char *const filled = g_platform_guard->temporary_buf_alloc(bytes, g_debug_owner);
        if (filled == NULL)
        {
            g_platform_guard->buf_release(was, g_debug_owner);
            return NULL;
        }
        VerbaLinea next = {filled, bytes, 0ULL};
        for (unsigned long long at = 0ULL; at < at_end;)
        {
            if ((at + mark_size <= at_end) &&
                (memor.cmp(&(MemoriaCfg){.src = was + at, .other = mark, .bytes = mark_size}) == 0))
            {
                mmgr_line_put(&next, args->withs[one]);
                at += mark_size;
            }
            else
            {
                mmgr_line_ch(&next, was[at]);
                at += 1ULL;
            }
        }
        at_end = next.at;
        (void)mmgr_line_finish(&next);
        g_platform_guard->buf_release(was, g_debug_owner);
        was = filled;
    }
    *size = at_end;
    return was;
}

// whether a string is digits alone, its number into `value`: a number past 64 bits stays a string
EMBED_INLINE int arguments_digits(const DebugArgumentsCtx *args)
{
    unsigned long long *value = args->value;
    unsigned long long whole = 0ULL;
    int digits = (args->length > 0ULL);
    for (unsigned long long at = 0ULL; digits && (at < args->length); at += 1ULL)
    {
        const unsigned long long digit = (unsigned long long)(args->text[at] - '0');
        // Explicit cast reads the byte as its code point
        digits = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->text[at]}) &&
                 (whole <= (18446744073709551615ULL - digit) / 10ULL);
        whole = (whole * 10ULL) + digit;
    }
    *value = whole;
    return digits;
}

static unsigned int arguments_fill(const DebugArgumentsCtx *args)
{
    Json *to = args->to;
    const Json *json = args->json;
    unsigned int from = args->from;
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = from,
                   .type = CFG_JSON_STRING))
    {
        unsigned long long length = 0ULL;
        const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = from, .length_pointer = &length);
        unsigned long long size = 0ULL;
        char *const filled =
            EMBED_CALL(arguments_string_fill, DebugArgumentsCtx, .text = text, .length = length, .names = args->names,
                       .withs = args->withs, .count = args->count, .size = &size);
        if (filled == NULL)
        {
            return JSON_NONE;
        }
        unsigned long long value = 0ULL;
        unsigned int made;
        if (args->numbered &&
            EMBED_CALL(arguments_digits, DebugArgumentsCtx, .text = filled, .length = size, .value = &value))
        {
            char number[32];
            VerbaLinea written = {number, sizeof(number), 0ULL};
            mmgr_line_decimal(&written, value, 1u);
            mmgr_line_finish(&written);
            made = EMBED_CALL(json_tree_text_length_type.json_number_init, JsonTreeTextLengthTypeCfg, .json = to,
                              .text = number);
        }
        else
        {
            // the node copies the text: the filled cell goes back
            made = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg, .json = to,
                              .text = filled, .length = size);
        }
        g_platform_guard->buf_release(filled, g_debug_owner);
        return made;
    }
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = from,
                   .type = CFG_JSON_ARRAY))
    {
        const unsigned int array =
            EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_ARRAY);
        for (unsigned int item = json->node[from].first; item != JSON_NONE; item = json->node[item].next)
        {
            EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = to, .array = array,
                       .value = EMBED_CALL(arguments_fill, DebugArgumentsCtx, .to = to, .json = json, .from = item,
                                           .names = args->names, .withs = args->withs, .count = args->count,
                                           .numbered = args->numbered));
        }
        return array;
    }
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = from,
                   .type = CFG_JSON_OBJECT))
    {
        const unsigned int object =
            EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT);
        for (unsigned int member = json->node[from].first; member != JSON_NONE; member = json->node[member].next)
        {
            const unsigned int value = EMBED_CALL(arguments_fill, DebugArgumentsCtx, .to = to, .json = json,
                                                  .from = member, .names = args->names, .withs = args->withs,
                                                  .count = args->count, .numbered = args->numbered);
            EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = object,
                       .name = json->text + json->node[member].key, .value = value);
        }
        return object;
    }
    return (from == JSON_NONE)
               ? EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_NULL)
               : EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .to = to, .from = json, .node = from);
}

static unsigned int cli_debug_fill(const CliDebugJsonCtx *args)
{
    const unsigned int filled =
        EMBED_CALL(arguments_fill, DebugArgumentsCtx, .to = args->to, .json = args->json, .from = args->from,
                   .names = args->names, .withs = args->withs, .count = args->count, .numbered = args->numbered);
    return filled;
}

// a text trimmed of spaces at both ends: its start, its length into `length`
EMBED_INLINE const char *arguments_trim(const DebugArgumentsCtx *args)
{
    unsigned long long *length = args->length_pointer;
    unsigned long long end = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES});
    unsigned long long start = 0ULL;
    // Explicit cast reads the character as the byte that the search takes
    while ((start < end) && (cellul.chr(&(CatenaFinitaCfg){
                                 .src = s_spaces, .cap = POOL_BYTES, .byte = (uint8_t)args->text[start]}) != NULL))
    {
        start += 1ULL;
    }
    // Explicit cast reads the character as the byte that the search takes
    while ((end > start) && (cellul.chr(&(CatenaFinitaCfg){
                                 .src = s_spaces, .cap = POOL_BYTES, .byte = (uint8_t)args->text[end - 1ULL]}) != NULL))
    {
        end -= 1ULL;
    }
    *length = end - start;
    return args->text + start;
}

// whether a pattern names a path, as one with a slash, a star or a dot that is not a module's dotted name does
EMBED_INLINE int arguments_names_path(const DebugArgumentsCtx *args)
{
    int marked = 0;
    int dotted = 1;
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->one, .cap = POOL_BYTES});
    marked = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->one, .at = 0ULL, .size = size,
                        .set = "/\\*.") < size;
    dotted = EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = args->one, .at = 0ULL,
                        .size = size, .classes = TEXT_CHARACTERS | TEXT_DIGITS | TEXT_END_ASCII, .set = "_.") == size;
    return marked && !dotted;
}

static void cli_debug_step_arguments(const CliDebugJsonLanguageCtx *args)
{
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->to, .node = args->arguments,
                    .type = CFG_JSON_OBJECT))
    {
        return;
    }
    const unsigned int skip = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->stepping, .name = "skip");
    const unsigned int ours_index = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                               .object = args->stepping, .name = "mine_only");
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->language, .other = "python", .cap = POOL_BYTES}))
    {
        const int ours_only =
            (ours_index == JSON_NONE) || EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx,
                                                    .json = args->json, .node = ours_index);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = args->to, .object = args->arguments,
                   .name = "justMyCode",
                   .value = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->to,
                                       .type = ours_only ? CFG_JSON_TRUE : CFG_JSON_FALSE));
        const unsigned int rules =
            EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->to, .type = CFG_JSON_ARRAY);
        unsigned int count = 0u;
        for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                              .json_read = args->json, .array = skip, .index = at) != JSON_NONE;
             at += 1u)
        {
            const char *const one =
                EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = args->json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                              .json_read = args->json, .array = skip, .index = at),
                           .fallback = "");
            unsigned long long length = 0ULL;
            const char *const trimmed =
                EMBED_CALL(arguments_trim, DebugArgumentsCtx, .text = one, .length_pointer = &length);
            if (length == 0ULL)
            {
                continue;
            }
            const unsigned int rule =
                EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->to, .type = CFG_JSON_OBJECT);
            EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = args->to, .object = rule,
                       .name = EMBED_CALL(arguments_names_path, DebugArgumentsCtx, .one = one) ? "path" : "module",
                       .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                           .json = args->to, .text = trimmed, .length = length));
            EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = args->to, .object = rule,
                       .name = "include",
                       .value = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->to,
                                           .type = CFG_JSON_FALSE));
            EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = args->to, .array = rules, .value = rule);
            count += 1u;
        }
        if (count > 0u)
        {
            EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = args->to,
                       .object = args->arguments, .name = "rules", .value = rules);
        }
        return;
    }
    char patterns[CLI_DEBUG_FILLED];
    VerbaLinea joined = {patterns, sizeof(patterns), 0ULL};
    mmgr_line_put(&joined, "settings set target.process.thread.step-avoid-regexp ");
    unsigned int count = 0u;
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                          .json_read = args->json, .array = skip, .index = at) != JSON_NONE;
         at += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const trimmed =
            EMBED_CALL(arguments_trim, DebugArgumentsCtx,
                       .text = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx,
                                          .json = args->json,
                                          .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                             .json_read = args->json, .array = skip, .index = at),
                                          .fallback = ""),
                       .length_pointer = &length);
        if (length > 0ULL)
        {
            mmgr_line_put(&joined, (count > 0u) ? "|" : "");
            mmgr_line_put_n(&joined, trimmed, length);
            count += 1u;
        }
    }
    if (count == 0u)
    {
        return;
    }
    const unsigned int had = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->to,
                                        .object = args->arguments, .name = "initCommands");
    const unsigned int commands =
        EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->to, .node = had,
                   .type = CFG_JSON_ARRAY)
            ? EMBED_CALL(json_tree.json_copy, JsonTreeCfg, .json = args->to, .node = had)
            : EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->to, .type = CFG_JSON_ARRAY);
    EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = args->to, .array = commands,
               .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                   .json = args->to, .text = joined.out, .length = joined.at));
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = args->to, .object = args->arguments,
               .name = "initCommands", .value = commands);
}

static void cli_debug_breakpoints_write(const CliDebugSessionCtx *args)
{
    static const char *const s_keys[3] = {"condition", "hitCondition", "logMessage"};
    static const char *const s_fields[3] = {"condition", "hits", "log"};
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u;
         EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                    .array = args->breakpoints, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                            .json_read = args->json, .array = args->breakpoints, .index = at);
        unsigned long long line = 0ULL;
        (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                         .json = args->json,
                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                            .object = one, .name = "line"),
                         .value_u64s = &line);
        mmgr_line_put(args->out, (at > 0u) ? ",{\"line\":" : "{\"line\":");
        mmgr_line_decimal(args->out, (line & 0xffffffffULL) + 1ULL, 1u);
        for (unsigned int field = 0u; field < 3u; field += 1u)
        {
            unsigned long long length = 0ULL;
            const char *const trimmed = EMBED_CALL(
                arguments_trim, DebugArgumentsCtx,
                .text = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx,
                                   .json = args->json,
                                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                      .json_read = args->json, .object = one, .name = s_fields[field]),
                                   .fallback = ""),
                .length_pointer = &length);
            if (length > 0ULL)
            {
                mmgr_line_put(args->out, ",\"");
                mmgr_line_put(args->out, s_keys[field]);
                mmgr_line_put(args->out, "\":");
                EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
                           .text_bytes = (const unsigned char *)trimmed, .length = length);
            }
        }
        mmgr_line_ch(args->out, '}');
    }
    mmgr_line_ch(args->out, ']');
}

// The bytecode of the function of a Python file that contains a line, as the tree's Python compiles
// it. A shim reads it. The call gives the shim to that Python as its input, with the file, then the line, counted from
// 1, as its words

// the shim that writes the bytecode of the function that contains a line of a Python file
static const char s_shim[] =
    "\n"
    "import dis, json, sys\n"
    "path, line = sys.argv[1], int(sys.argv[2])\n"
    "with open(path, encoding=\"utf-8\") as handle:\n"
    "    top = compile(handle.read(), path, \"exec\")\n"
    "best, codes = top, [top]\n"
    "while codes:\n"
    "    code = codes.pop()\n"
    "    lines = [number for _, _, number in code.co_lines() if number]\n"
    "    if lines and min(lines) <= line <= max(lines) and code is not top:\n"
    "        best = code\n"
    "    codes.extend(inner for inner in code.co_consts if hasattr(inner, \"co_lines\"))\n"
    "out = []\n"
    "for one in dis.get_instructions(best):\n"
    "    out.append({\"offset\": one.offset, \"name\": one.opname, \"argument\": one.argrepr, \"line\": "
    "one.positions.lineno if one.positions else None})\n"
    "print(json.dumps({\"name\": best.co_qualname if hasattr(best, \"co_qualname\") else best.co_name, "
    "\"instructions\": out}))\n";

typedef struct
{
    const RunResult *run_result;
    VerbaLinea *err_msg;
    const Json *json;
    unsigned int one;
    VerbaLinea *out;
} DebugBytecodeCtx;
// the last line of what the shim wrote to its errors, with the whole trimmed first, into `err_msg`. Where it wrote
// none, a note that the call could not read the bytecode
EMBED_INLINE void bytecode_fail(const DebugBytecodeCtx *args)
{
    unsigned long long start = 0ULL;
    unsigned long long end = args->run_result->err_size;
    // Explicit cast reads the character as the byte that the search takes
    while ((start < end) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = (uint8_t)args->run_result->err[start]}) != NULL))
    {
        start += 1ULL;
    }
    // Explicit cast reads the character as the byte that the search takes
    while ((end > start) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = (uint8_t)args->run_result->err[end - 1ULL]}) != NULL))
    {
        end -= 1ULL;
    }
    if (end == start)
    {
        mmgr_line_put(args->err_msg, command_line_message("debug-bytecode.cannot-read-bytecode"));
        return;
    }
    unsigned long long last = end;
    last = (start + EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg,
                               .text = args->run_result->err + start, .at = last - start, .set = "\n"));
    const unsigned long long stop = ((end > last) && (args->run_result->err[end - 1ULL] == '\r')) ? end - 1ULL : end;
    EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = args->err_msg,
               .text_bytes = (const unsigned char *)args->run_result->err + last, .length = stop - last);
}

// an instruction the shim wrote, written as the window reads one
EMBED_INLINE void bytecode_instruction(const DebugBytecodeCtx *args)
{
    const Json *json = args->json;
    VerbaLinea *out = args->out;
    unsigned long long line = 0ULL;
    unsigned long long name_size = 0ULL;
    unsigned long long argument_size = 0ULL;
    const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = args->one, .name = "name"),
                                        .length_pointer = &name_size);
    const char *const argument =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->one, .name = "argument"),
                   .length_pointer = &argument_size);
    char text[NAME_MAX_LEN * 4u];
    VerbaLinea joined = {text, sizeof(text), 0ULL};
    mmgr_line_put_n(&joined, (name != NULL) ? name : "", name_size);
    mmgr_line_ch(&joined, ' ');
    mmgr_line_put_n(&joined, (argument != NULL) ? argument : "", argument_size);
    unsigned long long start = 0ULL;
    unsigned long long end = joined.at;
    // Explicit cast reads the character as the byte that the search takes
    while ((start < end) && (cellul.chr(&(CatenaFinitaCfg){
                                 .src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = (uint8_t)text[start]}) != NULL))
    {
        start += 1ULL;
    }
    // Explicit cast reads the character as the byte that the search takes
    while ((end > start) && (cellul.chr(&(CatenaFinitaCfg){
                                 .src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = (uint8_t)text[end - 1ULL]}) != NULL))
    {
        end -= 1ULL;
    }
    mmgr_line_put(out, "{\"address\":");
    // the offset as JSON writes it, quoted as the window reads an address
    char offset[64];
    VerbaLinea offset_line = {offset, sizeof(offset), 0ULL};
    const unsigned int offset_node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                .object = args->one, .name = "offset");
    if (offset_node != JSON_NONE)
    {
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = offset_node,
                   .out = &offset_line, .indent = 0u, .sorted = 0);
    }
    else
    {
        mmgr_line_put(&offset_line, "null");
    }
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = out,
               .text_bytes = (const unsigned char *)offset_line.out, .length = offset_line.at);
    mmgr_line_put(out, ",\"text\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = out,
               .text_bytes = (const unsigned char *)text + start, .length = end - start);
    mmgr_line_put(out, ",\"bytes\":\"\",\"symbol\":\"\",\"line\":");
    if (EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx, .json = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->one, .name = "line"),
                   .value_u64s = &line))
    {
        mmgr_line_decimal(out, ((line > 0ULL) ? line - 1ULL : 0ULL) & 0xffffffffULL, 1u);
    }
    else
    {
        mmgr_line_put(out, "null");
    }
    mmgr_line_ch(out, '}');
}

int debug_bytecode(const DebugRootOutCfg *args)
{
    char python[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        mmgr_line_put(args->err_msg, command_line_message("debug-bytecode.no-python-found-read"));
        return 0;
    }
    char number[32];
    VerbaLinea line_text = {number, sizeof(number), 0ULL};
    mmgr_line_decimal(&line_text, (unsigned long long)args->line + 1ULL, 1u);
    mmgr_line_finish(&line_text);
    const char *const words[5] = {python, "-", args->path, number, NULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_buf = {why, sizeof(why), 0ULL};
    RunResult *const run_result = run_result_alloc();
    if (!EMBED_CALL(words_internal.run_result_feed, WordsCtx, .words = words, .folder = args->root, .settings = NULL,
                    .count = 0u, .input = s_shim, .length = sizeof(s_shim) - 1u, .run_result = run_result,
                    .err_msg = &err_buf))
    {
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        mmgr_line_put(args->err_msg, python);
        mmgr_line_put(args->err_msg, ": ");
        mmgr_line_put_n(args->err_msg, err_buf.out, err_buf.at);
        return 0;
    }
    if (run_result->code != 0LL)
    {
        EMBED_CALL(bytecode_fail, DebugBytecodeCtx, .run_result = run_result, .err_msg = args->err_msg);
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        return 0;
    }
    Json json;
    const unsigned int value =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json,
                   .text = run_result->out, .size = run_result->out_size, .nodes_more = 0u, .text_more = 0ULL,
                   .err_msg = args->err_msg, .owner = g_debug_owner);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    if (value == JSON_NONE)
    {
        g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json), .node_json_node_pointer = NULL,
                   .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
        return 0;
    }
    const unsigned int instructions = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                                 .object = value, .name = "instructions");
    unsigned long long name_size = 0ULL;
    const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = &json, .object = value, .name = "name"),
                                        .length_pointer = &name_size);
    mmgr_line_ch(args->out, '[');
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)((name != NULL) ? name : ""), .length = name_size);
    mmgr_line_put(args->out, ",[");
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                          .array = instructions, .index = at) != JSON_NONE;
         at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? "," : "");
        EMBED_CALL(bytecode_instruction, DebugBytecodeCtx, .json = &json,
                   .one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                     .array = instructions, .index = at),
                   .out = args->out);
    }
    mmgr_line_put(args->out, "]]");
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json), .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    return 1;
}

// The adapter that debugs a language, from the first toolchain found of those that have one for it. Also
// a program built for debugging, into build/debug/. The CMake or Meson build that makes it builds it, or the `builds`
// of the toolchain of its language

// the max toolchains one search names, and the max lines of a failed build reported
#define CLI_DEBUG_NAMED 64u
#define CLI_DEBUG_TAIL 12u

typedef struct
{
    Json *manifest;
    const Json *json;
    unsigned int array;
    const char *text;
    const unsigned int *named;
    unsigned int count;
    VerbaLinea *out;
    unsigned int *named_out;
    unsigned int *words;
    const char *ahead;
    unsigned long long size;
    const char *path;
    char *out_capacity;
    char *stem;
    unsigned int named_value;
    unsigned int words_node;
    const char *out_text;
    const char *program;
    Words *words_words_pointer;
    VerbaLinea *err_msg;
    char (*folders)[PATH_MAX_LEN];
} DebugFindCtx;
// a search's toolchains and the PATH's folders `folders` given back
EMBED_INLINE void find_release(const DebugFindCtx *args)
{
    g_platform_guard->buf_release(args->manifest->node,
                                  mmgr_owner_of_buf(platform_pool_series(), args->manifest->node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = args->manifest,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(args->folders, g_debug_owner);
}

// whether the array `array` of `json` contains the string `text`
EMBED_INLINE int find_contains(const DebugFindCtx *args)
{
    const Json *json = args->json;
    unsigned int array = args->array;
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                          .array = array, .index = at) != JSON_NONE;
         at += 1u)
    {
        const char *const one = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                              .json_read = json, .array = array, .index = at),
                                           .length_pointer = NULL);
        if ((one != NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = one, .other = args->text, .cap = POOL_BYTES})))
        {
            return 1;
        }
    }
    return 0;
}

// the names of the toolchains `named`, `count` of them, joined by the word "or" of the locale into `out`
EMBED_INLINE void find_names_join(const DebugFindCtx *args)
{
    const Json *json = args->json;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? command_line_message("list.or") : "");
        mmgr_line_put(args->out,
                      EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = json,
                                 .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                    .object = args->named[at], .name = "name"),
                                 .fallback = ""));
    }
}

// the toolchains `named`, `count` of them, with the one of id `ahead` put first, the others in their order
EMBED_INLINE void find_ahead_first(const DebugFindCtx *args)
{
    const Json *json = args->json;
    unsigned int first = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (!cellul.eq(&(CatenaFinitaCfg){
                .src = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = json,
                                  .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                     .object = args->named_out[at], .name = "id"),
                                  .fallback = ""),
                .other = args->ahead,
                .cap = POOL_BYTES}))
        {
            continue;
        }
        const unsigned int tool = args->named_out[at];
        const unsigned int word_text = args->words[at];
        for (unsigned int moved = at; moved > first; moved -= 1u)
        {
            args->named_out[moved] = args->named_out[moved - 1u];
            args->words[moved] = args->words[moved - 1u];
        }
        args->named_out[first] = tool;
        args->words[first] = word_text;
        first += 1u;
    }
}

static int cli_debug_adapter(const CliDebugErrMsgCtx *args)
{
    // the PATH's folders, a cell of this search, and the tool found
    char (*folders_found)[PATH_MAX_LEN] = NULL;
    Found found_tool = {0};
    Json *json = args->json_out;
    unsigned int *spec = args->spec;
    unsigned int named[CLI_DEBUG_NAMED];
    unsigned int specs[CLI_DEBUG_NAMED];
    unsigned int count = 0u;
    Json manifest_json;
    const unsigned int manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                             .json_out = &manifest_json, .nodes_more = 0u, .text_more = 0ULL);
    const char *const system = toolchains_system();
    for (unsigned int at = 0u; (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                           .json_read = &manifest_json, .array = manifest, .index = at) != JSON_NONE) &&
                               (count < CLI_DEBUG_NAMED);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                            .json_read = &manifest_json, .array = manifest, .index = at);
        const unsigned int debugger = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                 .json_read = &manifest_json, .object = one, .name = "debugger");
        const unsigned int systems = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                .json_read = &manifest_json, .object = debugger, .name = "systems");
        const int on_system =
            (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &manifest_json,
                        .array = systems, .index = 0u) == JSON_NONE) ||
            EMBED_CALL(find_contains, DebugFindCtx, .json = &manifest_json, .array = systems, .text = system);
        if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &manifest_json, .node = debugger,
                       .type = CFG_JSON_OBJECT) &&
            EMBED_CALL(find_contains, DebugFindCtx, .json = &manifest_json,
                       .array = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &manifest_json,
                                           .object = debugger, .name = "languages"),
                       .text = args->language) &&
            on_system)
        {
            named[count] = one;
            specs[count] = debugger;
            count += 1u;
        }
    }
    if (count == 0u)
    {
        EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &manifest_json);
        command_line_message_put(&(MessageCfg){.id = "debug-find.impero-no-debugger",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"language"},
                                               .values = (const char *const[]){args->language},
                                               .count = 1u});
        return 0;
    }
    EMBED_CALL(find_ahead_first, DebugFindCtx, .json = &manifest_json, .named_out = named, .words = specs,
               .count = count, .ahead = args->ahead);
    unsigned int folders = 0u;
    folders_found = toolchains_path_allocated(&folders, g_debug_owner);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(toolchains_json.find, ToolchainsJsonCfg, .json = &manifest_json, .tool = named[at],
                   .path_callback = (const char (*)[PATH_MAX_LEN])folders_found, .count = folders,
                   .found = &found_tool);
        const char *const names[1] = {
            EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = &manifest_json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &manifest_json,
                                          .object = specs[at], .name = "program"),
                       .fallback = "")};
        // A toolchain's name and id each go into a place of NAME_MAX_LEN. A name or id cut short would name another
        // toolchain, and so such a toolchain is no candidate
        const char *const tool_name =
            EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = &manifest_json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &manifest_json,
                                          .object = named[at], .name = "name"),
                       .fallback = "");
        const char *const tool_id =
            EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = &manifest_json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &manifest_json,
                                          .object = named[at], .name = "id"),
                       .fallback = "");
        const int fits = (cellul.len(&(CatenaFinitaCfg){.src = tool_name, .cap = NAME_MAX_LEN}) < NAME_MAX_LEN) &&
                         (cellul.len(&(CatenaFinitaCfg){.src = tool_id, .cap = NAME_MAX_LEN}) < NAME_MAX_LEN);
        if (fits && (found_tool.folder[0] != '\0') &&
            EMBED_CALL(toolchains_dir.program_in, ToolchainsDirCfg, .dir = found_tool.folder, .names = names,
                       .count = 1u, .path = args->program))
        {
            *spec = EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .to = json, .from = &manifest_json,
                               .node = specs[at]);
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->tool, .src = tool_name, .cap = NAME_MAX_LEN});
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->tool_id, .src = tool_id, .cap = NAME_MAX_LEN});
            EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &manifest_json);
            return 1;
        }
    }
    char tools[PATH_MAX_LEN];
    VerbaLinea tools_line = {tools, sizeof(tools), 0ULL};
    EMBED_CALL(find_names_join, DebugFindCtx, .json = &manifest_json, .named = named, .count = count,
               .out = &tools_line);
    (void)mmgr_line_finish(&tools_line);
    EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &manifest_json);
    command_line_message_put(&(MessageCfg){.id = "toolchains.debugger-not-found",
                                           .out = args->err_msg,
                                           .names = (const char *const[]){"tools"},
                                           .values = (const char *const[]){tools},
                                           .count = 1u});
    return 0;
}

// the last lines of what a build wrote that are not blank, CLI_DEBUG_TAIL of them at max, joined by "\n" into `out`
EMBED_INLINE void find_tail(const DebugFindCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    VerbaLinea *out = args->out;
    unsigned long long starts[CLI_DEBUG_TAIL];
    unsigned long long ends[CLI_DEBUG_TAIL];
    unsigned int count = 0u;
    for (unsigned long long start = 0ULL; start < size;)
    {
        const TextLine bounds =
            EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = start, .size = size);
        const unsigned long long next = bounds.next;
        unsigned long long end = bounds.stop;
        end = ((end > start) && (text[end - 1ULL] == '\r')) ? end - 1ULL : end;
        int blank = 1;
        {
            unsigned long long at = start;
            while (blank && (at < end))
            {
                // Explicit cast reads the character as the byte that the search takes
                blank =
                    (cellul.chr(&(CatenaFinitaCfg){.src = " \t\f\v\r", .cap = POOL_BYTES, .byte = (uint8_t)text[at]}) !=
                     NULL);
                at += 1ULL;
            }
        }
        if (!blank)
        {
            const unsigned int place = (count < CLI_DEBUG_TAIL) ? count : CLI_DEBUG_TAIL - 1u;
            for (unsigned int moved = 0u; (count >= CLI_DEBUG_TAIL) && (moved + 1u < CLI_DEBUG_TAIL); moved += 1u)
            {
                starts[moved] = starts[moved + 1u];
                ends[moved] = ends[moved + 1u];
            }
            starts[place] = start;
            ends[place] = end;
            count = (count < CLI_DEBUG_TAIL) ? count + 1u : count;
        }
        start = next;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(out, (at > 0u) ? "\n" : "");
        EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = out,
                   .text_bytes = (const unsigned char *)text + starts[at], .length = ends[at] - starts[at]);
    }
}

static int cli_debug_build_program(const CliDebugErrMsgProgramCtx *args)
{
    char tool[PATH_MAX_LEN];
    if (!EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = args->made->tool, .name = args->made->tool,
                    .path = tool, .err_msg = args->err_msg))
    {
        return 0;
    }
    char path[PATH_TEXT];
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = path, .size = sizeof(path));
    const PlatformSetting settings[1] = {{"PATH", path}};
    const int meson = (cellul.eq(&(CatenaFinitaCfg){.src = args->made->tool, .other = "meson", .cap = POOL_BYTES}));
    const char *const meson_words[6] = {tool, "compile", "-C", args->made->build, args->made->target, NULL};
    const char *const cmake_words[9] = {
        tool, "--build", args->made->build, "--target", args->made->target, "--config", args->made->config, NULL, NULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_buf = {why, sizeof(why), 0ULL};
    RunResult *const run_result = run_result_alloc();
    if (!EMBED_CALL(words_internal.run, WordsCtx, .words = meson ? meson_words : cmake_words, .folder = NULL,
                    .settings = settings, .count = 1u, .run_result = run_result, .err_msg = &err_buf))
    {
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        mmgr_line_put(args->err_msg, tool);
        mmgr_line_put(args->err_msg, ": ");
        mmgr_line_put_n(args->err_msg, err_buf.out, err_buf.at);
        return 0;
    }
    if (run_result->code != 0LL)
    {
        // what the build wrote to its output, then to its errors, as one text, a cell of their size
        char *const both =
            g_platform_guard->temporary_buf_alloc(run_result->out_size + run_result->err_size + 1ULL, g_debug_owner);
        command_line_message_put(&(MessageCfg){.id = "debug-find.build-failed",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"target"},
                                               .values = (const char *const[]){args->made->target},
                                               .count = 1u});
        if (both != NULL)
        {
            memor.cpy(&(MemoriaCfg){.dst = both, .src = run_result->out, .bytes = run_result->out_size});
            memor.cpy(&(MemoriaCfg){
                .dst = both + run_result->out_size, .src = run_result->err, .bytes = run_result->err_size});
            mmgr_line_put(args->err_msg, ":\n");
            EMBED_CALL(find_tail, DebugFindCtx, .text = both, .size = run_result->out_size + run_result->err_size,
                       .out = args->err_msg);
        }
        g_platform_guard->buf_release(both, g_debug_owner);
        EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
        return 0;
    }
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    memor.cpy(
        &(MemoriaCfg){.dst = args->program,
                      .src = args->made->program,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->made->program, .cap = POOL_BYTES}) + 1u});
    return 1;
}

// the extension that the file `path` names, lowercase, into `out`, sized for NAME_MAX_LEN. It is empty where the
// file has none. Also its name without its extension into `stem`, sized for PATH_MAX_LEN
EMBED_INLINE void find_name_parts(const DebugFindCtx *args)
{
    char *out = args->out_capacity;
    const char *name = args->path;
    const unsigned long long name_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->path + name_end) : name;
    const char *const dot =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = name,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}), .byte = '.');
    const int has = (dot != NULL) && (dot != name);
    VerbaLinea extension = {out, NAME_MAX_LEN, 0ULL};
    EMBED_CALL(text_out_name.append_lower, TextOutNameCfg, .out = &extension, .text = has ? (dot + 1) : "");
    mmgr_line_finish(&extension);
    VerbaLinea stem_line = {args->stem, PATH_MAX_LEN, 0ULL};
    mmgr_line_put_n(&stem_line, name,
                    has ? (unsigned long long)(dot - name)
                        : cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
    mmgr_line_finish(&stem_line);
}

// the words of the build of the found toolchain `named`, at `program`, filled in, put into `words`. That is the file's
// path, the program that it makes, and the toolchain's program. Each other "{name}" is the toolchain's program of that
// name in its folder. 1, or 0 with why given
EMBED_INLINE int find_build_words(const DebugFindCtx *args)
{
    const Json *json = args->json;
    const char *path = args->path;
    const char *out = args->out_text;
    Words *words = args->words_words_pointer;
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->program, .out = folder))
    {
        folder[0] = '\0';
    }
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                          .array = args->words_node, .index = at) != JSON_NONE;
         at += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const word_text =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                          .array = args->words_node, .index = at),
                       .length_pointer = &length);
        const char *const text = (word_text != NULL) ? word_text : "";
        if (cellul.eq(&(CatenaFinitaCfg){.src = text, .other = "{path}", .cap = POOL_BYTES}))
        {
            EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
                       .word_text = path);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = text, .other = "{out}", .cap = POOL_BYTES}))
        {
            EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
                       .word_text = out);
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = text, .other = "{program}", .cap = POOL_BYTES}))
        {
            EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
                       .word_text = args->program);
        }
        else if ((length >= 2ULL) && (text[0] == '{') && (text[length - 1ULL] == '}'))
        {
            char name[NAME_MAX_LEN];
            char found[PATH_MAX_LEN];
            VerbaLinea name_line = {name, sizeof(name), 0ULL};
            mmgr_line_put_n(&name_line, text + 1, length - 2ULL);
            mmgr_line_finish(&name_line);
            const char *const names[1] = {name};
            if (!EMBED_CALL(toolchains_dir.program_in, ToolchainsDirCfg, .dir = folder, .names = names, .count = 1u,
                            .path = found))
            {
                const char *const toolchain =
                    EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = json,
                               .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                  .object = args->named_value, .name = "name"),
                               .fallback = "");
                command_line_message_put(&(MessageCfg){.id = "toolchains.program-not-in-folder",
                                                       .out = args->err_msg,
                                                       .names = (const char *const[]){"toolchain", "program", "folder"},
                                                       .values = (const char *const[]){toolchain, name, folder},
                                                       .count = 3u});
                return 0;
            }
            EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
                       .word_text = found);
        }
        else
        {
            EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = words,
                       .word_text = text);
        }
    }
    return 1;
}

static int cli_debug_build(const CliDebugErrMsgLanguageCtx *args)
{
    // the PATH's folders, a cell of this search, and the tool found
    char (*folders_found)[PATH_MAX_LEN] = NULL;
    Found found_tool = {0};
    const char *path = args->path;
    int *built = args->built;
    char extension[NAME_MAX_LEN];
    char stem[PATH_MAX_LEN];
    char keys[2][NAME_MAX_LEN];
    EMBED_CALL(find_name_parts, DebugFindCtx, .path = path, .out_capacity = extension, .stem = stem);
    VerbaLinea key = {keys[0], sizeof(keys[0]), 0ULL};
    mmgr_line_put(&key, args->language);
    mmgr_line_ch(&key, '.');
    mmgr_line_put(&key, extension);
    mmgr_line_finish(&key);
    memor.cpy(&(MemoriaCfg){.dst = keys[1],
                            .src = args->language,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->language, .cap = POOL_BYTES}) + 1u});
    unsigned int named[CLI_DEBUG_NAMED];
    unsigned int words_of[CLI_DEBUG_NAMED];
    unsigned int count = 0u;
    *built = 0;
    Json json;
    const unsigned int manifest = EMBED_CALL(toolchains_json_nodes_more.manifest, ToolchainsJsonNodesMoreCfg,
                                             .json_out = &json, .nodes_more = 0u, .text_more = 0ULL);
    for (unsigned int one = 0u; one < 2u; one += 1u)
    {
        for (unsigned int at = 0u; (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                               .json_read = &json, .array = manifest, .index = at) != JSON_NONE) &&
                                   (count < CLI_DEBUG_NAMED);
             at += 1u)
        {
            const unsigned int tool = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                 .json_read = &json, .array = manifest, .index = at);
            const unsigned int words =
                EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                           .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                                .object = tool, .name = "builds"),
                           .name = keys[one]);
            if (words != JSON_NONE)
            {
                named[count] = tool;
                words_of[count] = words;
                count += 1u;
            }
        }
    }
    if (count == 0u)
    {
        EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &json);
        return 1;
    }
    EMBED_CALL(find_ahead_first, DebugFindCtx, .json = &json, .named_out = named, .words = words_of, .count = count,
               .ahead = args->ahead);
    unsigned int folders = 0u;
    folders_found = toolchains_path_allocated(&folders, g_debug_owner);
    unsigned int chosen = count;
    char compiler[PATH_MAX_LEN];
    {
        unsigned int at = 0u;
        while ((at < count) && (chosen == count))
        {
            EMBED_CALL(toolchains_json.find, ToolchainsJsonCfg, .json = &json, .tool = named[at],
                       .path_callback = (const char (*)[PATH_MAX_LEN])folders_found, .count = folders,
                       .found = &found_tool);
            if (found_tool.has_program)
            {
                chosen = at;
                memor.cpy(&(MemoriaCfg){
                    .dst = compiler,
                    .src = found_tool.program,
                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = found_tool.program, .cap = POOL_BYTES}) + 1u});
            }
            at += 1u;
        }
    }
    if (chosen == count)
    {
        char tools[PATH_MAX_LEN];
        VerbaLinea tools_line = {tools, sizeof(tools), 0ULL};
        EMBED_CALL(find_names_join, DebugFindCtx, .json = &json, .named = named, .count = count, .out = &tools_line);
        (void)mmgr_line_finish(&tools_line);
        EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &json);
        command_line_message_put(&(MessageCfg){.id = "toolchains.compiler-not-found",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"tools"},
                                               .values = (const char *const[]){tools},
                                               .count = 1u});
        return 0;
    }
    char out_folder[PATH_MAX_LEN];
    char build_folder[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = "build", .joined = build_folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = build_folder, .relative = "debug", .joined = out_folder);
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = out_folder))
    {
        EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &json);
        mmgr_line_put(args->err_msg, command_line_message("debug-find.build-debug-cannot-make"));
        return 0;
    }
    char out[PATH_MAX_LEN];
    // the stem's own extension, where it has one, gives way to the ending a program's name takes on this system
    if (system_facts()->program_end[0] != '\0')
    {
        const char *const dot =
            EMBED_CALL(text_byte.last, TextByteCfg, .text = stem,
                       .length_value = cellul.len(&(CatenaFinitaCfg){.src = stem, .cap = POOL_BYTES}), .byte = '.');
        if ((dot != NULL) && (dot != stem))
        {
            stem[dot - stem] = '\0';
        }
        VerbaLinea exe = {stem + cellul.len(&(CatenaFinitaCfg){.src = stem, .cap = POOL_BYTES}),
                          PATH_MAX_LEN - cellul.len(&(CatenaFinitaCfg){.src = stem, .cap = POOL_BYTES}), 0ULL};
        mmgr_line_put(&exe, system_facts()->program_end);
        mmgr_line_finish(&exe);
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = out_folder, .relative = stem, .joined = out);
    // the build's words, a cell of this call
    Words *const build_words = g_platform_guard->temporary_buf_alloc(sizeof(*build_words), g_debug_owner);
    if (build_words == NULL)
    {
        EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &json);
        mmgr_line_put(args->err_msg, command_line_message("debug-find.cell-words-build-read"));
        return 0;
    }
    build_words->count = 0u;
    build_words->used = 0u;
    build_words->full = 0;
    const int filled = EMBED_CALL(find_build_words, DebugFindCtx, .json = &json, .named_value = named[chosen],
                                  .words_node = words_of[chosen], .path = path, .out_text = out, .program = compiler,
                                  .words_words_pointer = build_words, .err_msg = args->err_msg);
    EMBED_CALL(find_release, DebugFindCtx, .folders = folders_found, .manifest = &json);
    if (filled && (build_words->count == 0u))
    {
        mmgr_line_put(args->err_msg, command_line_message("debug-find.build-no-program"));
    }
    if (!filled || (build_words->count == 0u))
    {
        g_platform_guard->buf_release(build_words, g_debug_owner);
        return 0;
    }
    char run_path[PATH_TEXT];
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = run_path, .size = sizeof(run_path));
    const PlatformSetting settings[1] = {{"PATH", run_path}};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_buf = {why, sizeof(why), 0ULL};
    RunResult *const run_result = run_result_alloc();
    const int run_result_well =
        EMBED_CALL(words_internal.run_result_within, WordsCtx, .words = build_words->word_text, .folder = args->root,
                   .settings = settings, .count = 1u, .input = NULL, .length = 0ULL,
                   .milliseconds_u64 = CLI_DEBUG_BUILDING, .run_result = run_result, .err_msg = &err_buf);
    if (!run_result_well)
    {
        mmgr_line_put(args->err_msg, build_words->word_text[0]);
        mmgr_line_put(args->err_msg, ": ");
        mmgr_line_put_n(args->err_msg, err_buf.out, err_buf.at);
    }
    if (run_result_well && run_result->stopped)
    {
        mmgr_line_put(args->err_msg, command_line_message("debug-find.build-took-longer-than"));
    }
    else if (run_result_well && (run_result->code != 0LL))
    {
        unsigned long long length = 0ULL;
        mmgr_line_put(args->err_msg, command_line_message("debug-find.build-debugging-failed"));
        // its errors, then its output, trimmed at both ends
        const unsigned long long start = args->err_msg->at;
        EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = args->err_msg,
                   .text_bytes = (const unsigned char *)run_result->err, .length = run_result->err_size);
        EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = args->err_msg,
                   .text_bytes = (const unsigned char *)run_result->out, .length = run_result->out_size);
        // Explicit cast reads the character as the byte that the search takes
        while ((args->err_msg->at > start) &&
               (cellul.chr(&(CatenaFinitaCfg){.src = " \t\r\n\f\v",
                                              .cap = POOL_BYTES,
                                              .byte = (uint8_t)args->err_msg->out[args->err_msg->at - 1ULL]}) != NULL))
        {
            args->err_msg->at -= 1ULL;
        }
        // Explicit cast reads the character as the byte that the search takes
        while ((start + length < args->err_msg->at) &&
               (cellul.chr(&(CatenaFinitaCfg){.src = " \t\r\n\f\v",
                                              .cap = POOL_BYTES,
                                              .byte = (uint8_t)args->err_msg->out[start + length]}) != NULL))
        {
            length += 1ULL;
        }
        memor.move_down(&(MemoriaCfg){.dst = args->err_msg->out + start,
                                      .src = args->err_msg->out + start + length,
                                      .bytes = args->err_msg->at - start - length});
        args->err_msg->at -= length;
    }
    const int done = run_result_well && !run_result->stopped && (run_result->code == 0LL);
    EMBED_CALL(words_internal.run_result_free, WordsCtx, .run_result = run_result);
    g_platform_guard->buf_release(build_words, g_debug_owner);
    if (done)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->program,
                                .src = out,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = out, .cap = POOL_BYTES}) + 1u});
        *built = 1;
    }
    return done;
}

// Orior's script in lldb. A watchpoint of orior's can see its bytes change. Then the program carries on,
// with a breakpoint of one stop at each place that its instruction can go next. The first one reached stops it and
// takes the others away.
//
// A step from Python into C sets a breakpoint of one stop on every line of the tree's own files. Also on the files that
// they name by `#line`, as Cython's do. The breakpoints go in the native modules of the tree that the process loaded

// The processes of the machine a session can attach to, by their names, this one and the system's
// idle process left out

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
#define CLI_DEBUG_PROCESS_TEXT (1ULL << 23u)

// the count of processes that a listing's capacity holds, and the bytes that its text's holds

typedef struct
{
    CliDebugProcessListing *listing;
    const char *text;
    const CliDebugProcess *one;
    const CliDebugProcess *other;
    unsigned int from;
    unsigned int to;
} DebugProcessesCtx;
// a text stored in the listing's text: where it starts, or where an empty one does where it does not fit
EMBED_INLINE unsigned long long processes_text_store(const DebugProcessesCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}) + 1ULL;
    if (args->listing->used + size > args->listing->text_capacity)
    {
        return 0ULL;
    }
    const unsigned long long at = args->listing->used;
    memor.cpy(&(MemoriaCfg){.dst = args->listing->text + at, .src = args->text, .bytes = size});
    args->listing->used += size;
    return at;
}

static void processes_list(const EachPidNameCommandCfg *args)
{
    CliDebugProcessListing *const listing = args->context;
    if ((args->pid == 0u) || (args->pid == listing->own) || (listing->count >= CLI_DEBUG_PROCESSES))
    {
        return;
    }
    listing->process[listing->count] = (CliDebugProcess){
        args->pid, EMBED_CALL(processes_text_store, DebugProcessesCtx, .listing = listing, .text = args->name),
        EMBED_CALL(processes_text_store, DebugProcessesCtx, .listing = listing, .text = args->command)};
    listing->count += 1u;
}

// whether process `one` comes before `other`: by name, case aside, then by number
EMBED_INLINE int processes_before(const DebugProcessesCtx *args)
{
    const char *left = args->text + args->one->name;
    const char *right = args->text + args->other->name;
    for (;; left += 1, right += 1)
    {
        // Explicit cast reads the byte as its code point
        const char a = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)*left});
        // Explicit cast reads the byte as its code point
        const char b = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)*right});
        if ((a != b) || (a == '\0'))
        {
            return (a != b) ? ((unsigned char)a < (unsigned char)b) : (args->one->pid < args->other->pid);
        }
    }
}

// the processes from `from` to `to` sorted, by halves merged through the sorting capacity
static void processes_sort(const DebugProcessesCtx *args)
{
    if (args->to - args->from < 2u)
    {
        return;
    }
    const unsigned int middle = args->from + ((args->to - args->from) / 2u);
    EMBED_CALL(processes_sort, DebugProcessesCtx, .listing = args->listing, .from = args->from, .to = middle);
    EMBED_CALL(processes_sort, DebugProcessesCtx, .listing = args->listing, .from = middle, .to = args->to);
    CliDebugProcess *const process = args->listing->process;
    unsigned int left = args->from;
    unsigned int right = middle;
    for (unsigned int at = args->from; at < args->to; at += 1u)
    {
        const int allocs_left =
            (left < middle) &&
            ((right >= args->to) || !EMBED_CALL(processes_before, DebugProcessesCtx, .text = args->listing->text,
                                                .one = &process[right], .other = &process[left]));
        args->listing->sorted[at] = allocs_left ? process[left] : process[right];
        left += allocs_left ? 1u : 0u;
        right += allocs_left ? 0u : 1u;
    }
    memor.cpy(&(MemoriaCfg){.dst = &process[args->from],
                            .src = &args->listing->sorted[args->from],
                            .bytes = (embed_word)(args->to - args->from) * sizeof(process[0])});
}

void debug_processes(const DebugOutErrMsgIdStepCfg *args)
{
    CliDebugProcessListing listing = {NULL,          0u,  CLI_DEBUG_PROCESSES, NULL, 1ULL, CLI_DEBUG_PROCESS_TEXT,
                                      process_own(), NULL};
    listing.process =
        g_platform_guard->temporary_buf_alloc(CLI_DEBUG_PROCESSES * sizeof(CliDebugProcess), g_debug_processes_owner);
    listing.text = g_platform_guard->temporary_buf_alloc(CLI_DEBUG_PROCESS_TEXT, g_debug_processes_owner);
    if ((listing.process != NULL) && (listing.text != NULL))
    {
        listing.text[0] = '\0';
        EMBED_CALL(context_internal.processes_each, ContextCtx, .each_callback = processes_list, .context = &listing);
        listing.sorted = g_platform_guard->temporary_buf_alloc(
            ((unsigned long long)listing.count + 1ULL) * sizeof(CliDebugProcess), g_debug_processes_owner);
    }
    const unsigned int count = (listing.sorted != NULL) ? listing.count : 0u;
    EMBED_CALL(processes_sort, DebugProcessesCtx, .listing = &listing, .from = 0u, .to = count);
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const name = listing.text + listing.process[at].name;
        const char *const command = listing.text + listing.process[at].command;
        mmgr_line_put(args->out, (at > 0u) ? ",{\"pid\":" : "{\"pid\":");
        mmgr_line_decimal(args->out, listing.process[at].pid, 1u);
        mmgr_line_put(args->out, ",\"name\":");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)name,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
        mmgr_line_put(args->out, ",\"command\":");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)command,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = command, .cap = POOL_BYTES}));
        mmgr_line_ch(args->out, '}');
    }
    mmgr_line_ch(args->out, ']');
    g_platform_guard->buf_release(listing.sorted, g_debug_processes_owner);
    g_platform_guard->buf_release(listing.text, g_debug_processes_owner);
    g_platform_guard->buf_release(listing.process, g_debug_processes_owner);
}

// A session's steps, and the step from the tree's Python into its own C and back out. Also lldb's own
// commands and orior's script in lldb, and a stop where the bytes of a name change

static int cli_debug_lldb_command(const CliDebugSessionErrMsgCtx *args)
{
    CliDebugAnswer *const answer = cli_debug_answer_alloc();
    char expression[PATH_MAX_LEN * 2u];
    VerbaLinea command = {expression, sizeof(expression), 0ULL};
    mmgr_line_ch(&command, '`');
    mmgr_line_put(&command, args->text);
    mmgr_line_put(&answer->args.line, "{\"expression\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &answer->args.line,
               .text_bytes = (const unsigned char *)command.out, .length = command.at);
    mmgr_line_put(&answer->args.line, ",\"context\":\"repl\"}");
    if (!EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx, .session = args->session,
                    .command = "evaluate", .answer = answer, .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS,
                    .err_msg = args->err_msg))
    {
        EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
        return 0;
    }
    unsigned long long length = 0ULL;
    const char *const result =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &answer->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &answer->json,
                                      .object = answer->root, .name = "result"),
                   .length_pointer = &length);
    const char *const result_text = (result != NULL) ? result : "";
    const unsigned long long size = (result != NULL) ? length : 0ULL;
    unsigned long long start = 0ULL;
    unsigned long long end = size;
    // Explicit cast reads the character as the byte that the search takes
    while ((start < size) && (cellul.chr(&(CatenaFinitaCfg){
                                  .src = s_spaces, .cap = POOL_BYTES, .byte = (uint8_t)result_text[start]}) != NULL))
    {
        start += 1ULL;
    }
    // Explicit cast reads the character as the byte that the search takes
    while ((end > start) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = s_spaces, .cap = POOL_BYTES, .byte = (uint8_t)result_text[end - 1ULL]}) != NULL))
    {
        end -= 1ULL;
    }
    const int failed = (end - start >= 6ULL) &&
                       (memor.cmp(&(MemoriaCfg){.src = result_text + start, .other = "error:", .bytes = 6u}) == 0);
    if (failed)
    {
        // lldb reports a command failed in the answer's text
        EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = args->err_msg,
                   .text_bytes = (const unsigned char *)result_text + start, .length = end - start);
    }
    else
    {
        EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)result_text, .length = size);
    }
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
    return !failed;
}

static int cli_debug_lldb_script(const CliDebugSessionErrMsgCtx *args)
{
    const int scripted = (int)EMBED_ATOMIC_LOAD(&args->session->scripted);
    if (scripted)
    {
        return 1;
    }
    char temporary[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char script[PATH_MAX_LEN];
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = temporary);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = temporary, .relative = "orior-lldb", .joined = folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "orior_lldb.py", .joined = script);
    if (!EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder) ||
        !EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = script,
                    .bytes = s_cli_debug_lldb_script,
                    .size = cellul.len(&(CatenaFinitaCfg){.src = s_cli_debug_lldb_script, .cap = POOL_BYTES})))
    {
        command_line_message_put(&(MessageCfg){.id = "debug-step.cannot-write-lldb-script",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"script"},
                                               .values = (const char *const[]){script},
                                               .count = 1u});
        return 0;
    }
    char command[PATH_MAX_LEN + 64u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, "command script import \"");
    (void)EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = &line, .text = script, .from = '\\',
                     .to = '/');
    mmgr_line_ch(&line, '"');
    mmgr_line_finish(&line);
    char out_buf[ERR_MSG_MAX_LEN];
    VerbaLinea out = {out_buf, sizeof(out_buf), 0ULL};
    if (!EMBED_CALL(cli_debug_session_err_msg_internal.lldb_command, CliDebugSessionErrMsgCtx, .session = args->session,
                    .text = command, .out = &out, .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_ATOMIC_STORE(&args->session->scripted, 1u);
    return 1;
}

typedef struct
{
    CliDebugSession *session;
    long long thread;
    VerbaLinea *err_msg;
    const char *how;
    int wait;
} DebugStepCtx;
// whether the native session taken steps out into the Python that called it. Its caller is a frame that lldb names by
// its module and symbol, which is no file
EMBED_INLINE int step_out_to_python(const DebugStepCtx *args)
{
    CliDebugSession *session = args->session;
    VerbaLinea *err_msg = args->err_msg;
    CliDebugAnswer *const answer = cli_debug_answer_alloc();
    mmgr_line_put(&answer->args.line, "{\"threadId\":");
    mmgr_line_decimal_signed(&answer->args.line, args->thread);
    mmgr_line_put(&answer->args.line, ",\"startFrame\":0,\"levels\":200}");
    if (!EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx, .session = session,
                    .command = "stackTrace", .answer = answer, .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS,
                    .err_msg = err_msg))
    {
        EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
        return -1;
    }
    const Json *const reply = &answer->json;
    const unsigned int caller =
        EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                   .array = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                       .object = answer->root, .name = "stackFrames"),
                   .index = 1u);
    const char *const path =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = reply, .object = caller, .name = "source"),
                                      .name = "path"),
                   .length_pointer = NULL);
    const int out = (caller == JSON_NONE) || (path == NULL) ||
                    !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path);
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
    return out;
}

// `how` sent to the session taken for `thread`, waited on where `wait`: 1, or 0 with why given
EMBED_INLINE int step_send(const DebugStepCtx *args)
{
    int wait = args->wait;
    VerbaLinea *err_msg = args->err_msg;
    char arguments[64];
    VerbaLinea args_local = {arguments, sizeof(arguments), 0ULL};
    mmgr_line_put(&args_local, "{\"threadId\":");
    mmgr_line_decimal_signed(&args_local, args->thread);
    mmgr_line_ch(&args_local, '}');
    if (wait)
    {
        LspAnswer answer;
        const int answered = EMBED_CALL(dap_err_msg.request, DapErrMsgCfg, .dap = args->session->dap,
                                        .command = args->how, .arguments = args_local.out, .length = args_local.at,
                                        .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS, .answer = &answer, .err_msg = err_msg);
        g_platform_guard->buf_release(answer.message, g_debug_owner);
        return answered;
    }
    unsigned long long seq = 0ULL;
    if (!EMBED_CALL(dap_err_msg_command.send, DapErrMsgCommandCfg, .dap = args->session->dap, .command = args->how,
                    .arguments = args_local.out, .length = args_local.at, .seq_pointer = &seq, .err_msg = err_msg))
    {
        return 0;
    }
    EMBED_CALL(dap_err_msg_command_seq.forgotten, DapErrMsgCommandSeqCfg, .dap = args->session->dap, .seq = seq);
    return 1;
}

int debug_step(const DebugOutErrMsgIdThreadHowCfg *args)
{
    static const char *const s_hows[7] = {"continue", "next",     "stepIn",         "stepOut",
                                          "pause",    "stepBack", "reverseContinue"};
    int known = 0;
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        known = known || (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = s_hows[at], .cap = POOL_BYTES}));
    }
    if (!known)
    {
        command_line_message_put(&(MessageCfg){.id = "debug-step.not-step",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"how"},
                                               .values = (const char *const[]){args->how},
                                               .count = 1u});
        return 0;
    }
    CliDebugSession *const session =
        EMBED_CALL(cli_debug_err_msg_id_internal.take, CliDebugErrMsgIdCtx, .id = args->id, .err_msg = args->err_msg);
    if (session == NULL)
    {
        return 0;
    }
    const int has_parent = session->info.has_parent;
    const unsigned long long parent = session->info.parent;
    // a step out of the tree's C into the Python that called it lets the native code run on. It stops the Python at the
    // next line that it runs
    CliDebugSession *const sibling =
        (cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "stepOut", .cap = POOL_BYTES})) && has_parent
            ? EMBED_CALL(cli_debug_err_msg_id_internal.native_get, CliDebugErrMsgIdCtx, .id = parent)
            : NULL;
    const int across = (sibling != NULL) && (sibling == session);
    if (sibling != NULL)
    {
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = sibling);
    }
    if (across)
    {
        const int leaves = EMBED_CALL(step_out_to_python, DebugStepCtx, .session = session, .thread = args->thread,
                                      .err_msg = args->err_msg);
        if (leaves != 0)
        {
            CliDebugSession *const python = (leaves > 0)
                                                ? EMBED_CALL(cli_debug_err_msg_id_internal.take, CliDebugErrMsgIdCtx,
                                                             .id = parent, .err_msg = args->err_msg)
                                                : NULL;
            // debugpy pauses every thread, whichever the request names
            const int stepped = (python != NULL) &&
                                EMBED_CALL(step_send, DebugStepCtx, .session = session, .how = "continue",
                                           .thread = args->thread, .wait = 1, .err_msg = args->err_msg) &&
                                EMBED_CALL(step_send, DebugStepCtx, .session = python, .how = "pause",
                                           .thread = args->thread, .wait = 0, .err_msg = args->err_msg);
            if (python != NULL)
            {
                EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = python);
            }
            EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = session);
            mmgr_line_put(args->out, stepped ? "null" : "");
            return stepped;
        }
    }
    // the C that a Python step runs can stop the whole process at a native breakpoint. That can come before the
    // Python's debugger, which answers from inside the process, reports that the step began. In a session whose process
    // a native session also debugs, the call sends the step and does not wait on it
    CliDebugSession *const native =
        (!cellul.eq(&(CatenaFinitaCfg){.src = args->how, .other = "pause", .cap = POOL_BYTES}))
            ? EMBED_CALL(cli_debug_err_msg_id_internal.native_get, CliDebugErrMsgIdCtx, .id = args->id)
            : NULL;
    const int stepped = EMBED_CALL(step_send, DebugStepCtx, .session = session, .how = args->how,
                                   .thread = args->thread, .wait = native == NULL, .err_msg = args->err_msg);
    if (native != NULL)
    {
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = native);
    }
    EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = session);
    if (stepped)
    {
        mmgr_line_put(args->out, "null");
    }
    return stepped;
}

// The two sessions of a step across: the Python session and the native one under it
typedef struct
{
    CliDebugSession *python;
    CliDebugSession *native;
} CliDebugAcross;

// both sessions marked with the step across of the native one, which their next stop ends, as a job of the sessions
static void step_across_marked_job(void *context)
{
    // Explicit cast reads the context as the two sessions of the step across
    const CliDebugAcross *const across = (const CliDebugAcross *)context;
    across->python->has_across = 1;
    across->python->across = across->native->info.id;
    across->native->has_across = 1;
    across->native->across = across->native->info.id;
}

int debug_step_across(const DebugRootOutErrMsgCfg *args)
{
    CliDebugSession *const python =
        EMBED_CALL(cli_debug_err_msg_id_internal.take, CliDebugErrMsgIdCtx, .id = args->id, .err_msg = args->err_msg);
    if (python == NULL)
    {
        return 0;
    }
    CliDebugSession *const native =
        EMBED_CALL(cli_debug_err_msg_id_internal.native_get, CliDebugErrMsgIdCtx, .id = args->id);
    if (native == NULL)
    {
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = python);
        return EMBED_CALL(debug_out_err_msg_id_thread_how.step, DebugOutErrMsgIdThreadHowCfg, .id = args->id,
                          .how = "stepIn", .thread = args->thread, .out = args->out, .err_msg = args->err_msg);
    }
    char command[PATH_MAX_LEN * 2u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    char slashed[PATH_MAX_LEN];
    VerbaLinea slashed_line = {slashed, sizeof(slashed), 0ULL};
    (void)EMBED_CALL(command_line_text_from.append_swap, TextFromCfg, .out = &slashed_line, .text = args->root,
                     .from = '\\', .to = '/');
    mmgr_line_put(&line, "script print(orior_lldb.across(lldb.debugger.GetSelectedTarget(), ");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &line,
               .text_bytes = (const unsigned char *)slashed_line.out, .length = slashed_line.at);
    mmgr_line_put(&line, ", \"" CLI_DEBUG_ACROSS "\"))");
    mmgr_line_finish(&line);
    char count_buf[ERR_MSG_MAX_LEN];
    VerbaLinea count = {count_buf, sizeof(count_buf), 0ULL};
    if (!EMBED_CALL(cli_debug_session_err_msg_internal.lldb_script, CliDebugSessionErrMsgCtx, .session = native,
                    .err_msg = args->err_msg) ||
        !EMBED_CALL(cli_debug_session_err_msg_internal.lldb_command, CliDebugSessionErrMsgCtx, .session = native,
                    .text = command, .out = &count, .err_msg = args->err_msg))
    {
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = native);
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = python);
        return 0;
    }
    // the count of places the script set a breakpoint at, the whole answer trimmed, 0 where it is no number
    unsigned long long start = 0ULL;
    unsigned long long end = count.at;
    // Explicit cast reads the character as the byte that the search takes
    while ((start < end) && (cellul.chr(&(CatenaFinitaCfg){
                                 .src = s_spaces, .cap = POOL_BYTES, .byte = (uint8_t)count.out[start]}) != NULL))
    {
        start += 1ULL;
    }
    // Explicit cast reads the character as the byte that the search takes
    while ((end > start) && (cellul.chr(&(CatenaFinitaCfg){
                                 .src = s_spaces, .cap = POOL_BYTES, .byte = (uint8_t)count.out[end - 1ULL]}) != NULL))
    {
        end -= 1ULL;
    }
    unsigned long long positioned = 0ULL;
    int number = (end > start) && (end - start <= 19ULL);
    {
        unsigned long long at = start;
        while (number && (at < end))
        {
            // Explicit cast reads the byte as its code point
            number = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)count.out[at]});
            positioned = (positioned * 10ULL) + (unsigned long long)(count.out[at] - '0');
            at += 1ULL;
        }
    }
    positioned = number ? positioned : 0ULL;
    if (positioned > 0ULL)
    {
        CliDebugAcross across = {python, native};
        cli_debug_run(step_across_marked_job, &across);
    }
    EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = native);
    EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = python);
    return EMBED_CALL(debug_out_err_msg_id_thread_how.step, DebugOutErrMsgIdThreadHowCfg, .id = args->id,
                      .how = "stepIn", .thread = args->thread, .out = args->out, .err_msg = args->err_msg);
}

// A stop where the bytes of a name change, as the adapter takes data breakpoints. The call sets each
// again whole with each one added. Where lldb-dap ends at the report of the stop of one, as on Windows, it goes through
// lldb's own watchpoints

typedef struct
{
    CliDebugSession *session;
    const char *data;
    VerbaLinea *err_msg;
    const char *text;
    unsigned long long size;
    unsigned int *number;
} DebugWatchCtx;

// the watchpoint's number lldb names in what it answers, "Watchpoint created: Watchpoint 1: addr = ...", into
// `number`: 1, or 0 where it names none
EMBED_INLINE int watch_number(const DebugWatchCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int *number = args->number;
    static const char s_mark[] = "Watchpoint ";
    const unsigned long long mark = sizeof(s_mark) - 1u;
    // each piece of the text between the marks, the first before any, read to its first colon
    for (unsigned long long start = 0ULL; start <= size;)
    {
        // the next mark from `start`, or the text's end where none stays
        const char *const found = cellul.find(
            &(CatenaFinitaCfg){.src = text + start, .cap = size - start, .other = s_mark, .other_cap = mark});
        const unsigned long long end = (found != NULL) ? (unsigned long long)(found - text) : size;
        const unsigned long long colon = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                    .at = start, .size = end, .set = ":");
        // the piece before the colon, the spaces at either end left off
        const unsigned long long first = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                                    .at = start, .size = colon, .set = s_spaces);
        const unsigned long long last = (first < colon)
                                            ? EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                                                         .text = text, .at = colon, .set = s_spaces)
                                            : first;
        unsigned long long value = 0ULL;
        int digits = (last > first) && (last - first <= 10ULL);
        for (unsigned long long at = first; digits && (at < last); at += 1ULL)
        {
            // Explicit cast reads the byte as its code point
            digits = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]});
            value = (value * 10ULL) + (unsigned long long)(text[at] - '0');
        }
        if (digits && (value <= 0xffffffffULL))
        {
            *number = (unsigned int)value;
            return 1;
        }
        if (end == size)
        {
            break;
        }
        start = end + mark;
    }
    return 0;
}

// the bytes that lldb names as "address/size", watched by a watchpoint of lldb's own. Then orior's script turns its
// stop into a stop at the next instruction that the program runs. 1, or 0 with why
EMBED_INLINE int watch_by_lldb(const DebugWatchCtx *args)
{
    CliDebugSession *session = args->session;
    VerbaLinea *err_msg = args->err_msg;
    const char *const slash = cellul.chr(&(CatenaFinitaCfg){.src = args->data, .cap = POOL_BYTES, .byte = '/'});
    if (slash == NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "debug-watch.lldb-named-bytes",
                                               .out = err_msg,
                                               .names = (const char *const[]){"data"},
                                               .values = (const char *const[]){args->data},
                                               .count = 1u});
        return 0;
    }
    const char *address = args->data;
    while ((address < slash) && (address[0] == '0') && ((address[1] == 'x') || (address[1] == 'X')))
    {
        address += 2;
    }
    char command[NAME_MAX_LEN * 2u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, "watchpoint set expression -w write -s ");
    mmgr_line_put(&line, slash + 1);
    mmgr_line_put(&line, " -- 0x");
    mmgr_line_put_n(&line, address, (unsigned long long)(slash - address));
    mmgr_line_finish(&line);
    char answer_buf[ERR_MSG_MAX_LEN];
    VerbaLinea answer = {answer_buf, sizeof(answer_buf), 0ULL};
    unsigned int number = 0u;
    if (!EMBED_CALL(cli_debug_session_err_msg_internal.lldb_script, CliDebugSessionErrMsgCtx, .session = session,
                    .err_msg = err_msg) ||
        !EMBED_CALL(cli_debug_session_err_msg_internal.lldb_command, CliDebugSessionErrMsgCtx, .session = session,
                    .text = command, .out = &answer, .err_msg = err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(watch_number, DebugWatchCtx, .text = answer.out, .size = answer.at, .number = &number))
    {
        // lldb's answer, the spaces at either end left off
        const unsigned long long start = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg,
                                                    .text = answer.out, .at = 0ULL, .size = answer.at, .set = s_spaces);
        const unsigned long long end = (start < answer.at)
                                           ? EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                                                        .text = answer.out, .at = answer.at, .set = s_spaces)
                                           : start;
        mmgr_line_put_n(err_msg, answer.out + start, end - start);
        return 0;
    }
    line.at = 0ULL;
    mmgr_line_put(&line, "watchpoint command add -F orior_lldb.changed ");
    mmgr_line_decimal(&line, number, 1u);
    mmgr_line_finish(&line);
    answer.at = 0ULL;
    if (!EMBED_CALL(cli_debug_session_err_msg_internal.lldb_command, CliDebugSessionErrMsgCtx, .session = session,
                    .text = command, .out = &answer, .err_msg = err_msg))
    {
        return 0;
    }
    EMBED_ATOMIC_STORE(&session->watching, 1u);
    return 1;
}

// A data breakpoint added: the session, the breakpoint, the answer its request goes in, and whether the session had
// room for it
typedef struct
{
    CliDebugSession *session;
    const char *data;
    CliDebugAnswer *answer;
    int capacity;
} CliDebugWatching;

// the data breakpoint put after the session's where it has room, and each of them written into the answer, as a job
// of the sessions
static void watch_listed_job(void *context)
{
    // Explicit cast reads the context as the data breakpoint added
    CliDebugWatching *const listing = (CliDebugWatching *)context;
    CliDebugSession *const session = listing->session;
    listing->capacity = (session->data_count < session->data_capacity);
    if (listing->capacity)
    {
        // the breakpoint's text with its end written into its place of the data cell, cut to the place
        char placed[NAME_MAX_LEN];
        VerbaLinea line = {placed, sizeof(placed), 0ULL};
        mmgr_line_put_max(&line, listing->data, NAME_MAX_LEN - 1u);
        (void)mmgr_line_finish(&line);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = session->data_cell,
                                .offset = (unsigned long long)session->data_count * NAME_MAX_LEN,
                                .src = placed,
                                .bytes = NAME_MAX_LEN});
        session->data_count += 1u;
    }
    mmgr_line_put(&listing->answer->args.line, "{\"breakpoints\":[");
    for (unsigned int at = 0u; at < session->data_count; at += 1u)
    {
        char placed[NAME_MAX_LEN];
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = session->data_cell,
                                                                     .offset = (unsigned long long)at * NAME_MAX_LEN,
                                                                     .dst = placed,
                                                                     .bytes = NAME_MAX_LEN});
        mmgr_line_put(&listing->answer->args.line, (at > 0u) ? ",{\"dataId\":" : "{\"dataId\":");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &listing->answer->args.line,
                   .text_bytes = (const unsigned char *)placed,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = placed, .cap = NAME_MAX_LEN}));
        mmgr_line_put(&listing->answer->args.line, ",\"accessType\":\"write\"}");
    }
}

// the data breakpoint `data` added to the session's and all of them set again
EMBED_INLINE int watch_set(const DebugWatchCtx *args)
{
    CliDebugSession *session = args->session;
    VerbaLinea *err_msg = args->err_msg;
    CliDebugAnswer *const answer = cli_debug_answer_alloc();
    CliDebugWatching watching = {session, args->data, answer, 0};
    cli_debug_run(watch_listed_job, &watching);
    const int capacity = watching.capacity;
    mmgr_line_put(&answer->args.line, "]}");
    if (!capacity)
    {
        EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
        mmgr_line_put(err_msg, command_line_message("debug-watch.session-already-watches-maximum"));
        return 0;
    }
    const int set = EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx,
                               .session = session, .command = "setDataBreakpoints", .answer = answer,
                               .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS, .err_msg = err_msg);
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
    return set;
}

int debug_watch_data(const DebugOutCfg *args)
{
    CliDebugSession *const session =
        EMBED_CALL(cli_debug_err_msg_id_internal.take, CliDebugErrMsgIdCtx, .id = args->id, .err_msg = args->err_msg);
    if (session == NULL)
    {
        return 0;
    }
    CliDebugAnswer *const answer = cli_debug_answer_alloc();
    mmgr_line_put(&answer->args.line, "{\"name\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = &answer->args.line,
               .text_bytes = (const unsigned char *)args->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}));
    if (args->has_reference)
    {
        mmgr_line_put(&answer->args.line, ",\"variablesReference\":");
        mmgr_line_decimal_signed(&answer->args.line, args->reference);
    }
    if (args->has_bytes)
    {
        mmgr_line_put(&answer->args.line, ",\"asAddress\":true,\"bytes\":");
        mmgr_line_decimal(&answer->args.line, args->bytes, 1u);
    }
    mmgr_line_ch(&answer->args.line, '}');
    if (!EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx, .session = session,
                    .command = "dataBreakpointInfo", .answer = answer, .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS,
                    .err_msg = args->err_msg))
    {
        EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = session);
        return 0;
    }
    const Json *const info = &answer->json;
    char data[NAME_MAX_LEN];
    char description[ERR_MSG_MAX_LEN];
    const char *const named =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = info,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = info,
                                      .object = answer->root, .name = "dataId"),
                   .length_pointer = NULL);
    const char *const described =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = info,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = info,
                                      .object = answer->root, .name = "description"),
                   .length_pointer = NULL);
    // an id cut short would watch other data, or none
    const int named_long =
        (named != NULL) && (cellul.len(&(CatenaFinitaCfg){.src = named, .cap = sizeof(data)}) == sizeof(data));
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = data, .src = (named != NULL) ? named : "", .cap = sizeof(data)});
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = description, .src = (described != NULL) ? described : args->name, .cap = sizeof(description)});
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
    if (named_long)
    {
        mmgr_line_put(args->err_msg, command_line_message("debug-watch.data-id-too-long"));
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = session);
        return 0;
    }
    if (named == NULL)
    {
        mmgr_line_put(args->err_msg,
                      (described != NULL) ? description : command_line_message("debug-watch.adapter-cannot-watch"));
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = session);
        return 0;
    }
    int watched = 0;
    // Where lldb-dap ends as it reports a stop at a watchpoint, the watchpoint is lldb's own. Its script stops the
    // program at the next instruction the program runs
    if (system_facts()->lldb_watch_by_script &&
        cellul.eq(&(CatenaFinitaCfg){.src = session->program, .other = "lldb-dap", .cap = POOL_BYTES}))
    {
        watched = EMBED_CALL(watch_by_lldb, DebugWatchCtx, .session = session, .data = data, .err_msg = args->err_msg)
                      ? 1
                      : -1;
    }
    if (watched == 0)
    {
        watched =
            EMBED_CALL(watch_set, DebugWatchCtx, .session = session, .data = data, .err_msg = args->err_msg) ? 1 : -1;
    }
    EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = session);
    if (watched < 0)
    {
        return 0;
    }
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)description,
               .length = cellul.len(&(CatenaFinitaCfg){.src = description, .cap = POOL_BYTES}));
    return 1;
}
