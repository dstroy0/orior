// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_internal.h: what the debug sources share. That is the sessions, each in a place of its own, the adapter that
// each connects to, and what each is. Also the marks that the code reads its stops by
#ifndef DEBUG_INTERNAL_H
#define DEBUG_INTERNAL_H
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/debug/debug.h"
#include "../builds/compile_db.h"
#include "embed_dispatch_layout.h"

typedef struct CliDebugErrMsgCtx CliDebugErrMsgCtx;
typedef struct CliDebugErrMsgLanguageCtx CliDebugErrMsgLanguageCtx;
typedef struct CliDebugJsonCtx CliDebugJsonCtx;
typedef struct CliDebugSessionCtx CliDebugSessionCtx;
typedef struct CliDebugOutCtx CliDebugOutCtx;
typedef struct CliDebugSessionCommandCtx CliDebugSessionCommandCtx;
typedef struct CliDebugJsonLanguageCtx CliDebugJsonLanguageCtx;
typedef struct CliDebugTextCtx CliDebugTextCtx;
typedef struct CliDebugSessionErrMsgCtx CliDebugSessionErrMsgCtx;
typedef struct CliDebugErrMsgProgramCtx CliDebugErrMsgProgramCtx;
typedef struct CliDebugJsonNodeCtx CliDebugJsonNodeCtx;
typedef struct CliDebugJsonNodeFallbackCtx CliDebugJsonNodeFallbackCtx;
typedef struct CliDebugJsonNodeValueU64sCtx CliDebugJsonNodeValueU64sCtx;
typedef struct CliDebugInfoCtx CliDebugInfoCtx;
typedef struct CliDebugErrMsgIdCtx CliDebugErrMsgIdCtx;
typedef struct CliDebugFileCtx CliDebugFileCtx;
typedef struct CliDebugCtx CliDebugCtx;

// the max requests sent to adapters at once, and the max bytes of a request's arguments
#define CLI_DEBUG_ANSWERS 4u
#define CLI_DEBUG_ARGS (1ULL << 20u)

// the max sessions at once, one adapter each, and the exceptions that one adapter can stop on. Also the max breakpoints
// that the reader placed that a session stores, its data breakpoints, and the size that the code takes each list with.
// Also the nodes and bytes over an event's own that the code reads its tree with, for what a stop rewritten adds
#define CLI_DEBUG_SESSIONS DAPS_MAX
#define CLI_DEBUG_FILTERS 32u
#define CLI_DEBUG_POSITIONED 4096u
#define CLI_DEBUG_DATA 256u
#define CLI_DEBUG_EVENT_MORE_NODES 8u
#define CLI_DEBUG_EVENT_MORE_TEXT 64u
// the max nodes and bytes of the adapter's spec and the launch's arguments that a session starts with. The code takes
// the tree's cell when it plans the session, and gives it back when it frees the session's place
#define CLI_DEBUG_START_NODES 8192u
#define CLI_DEBUG_START_TEXT (1u << 18u)

// how long, in milliseconds, the adapter has to start, to be ready for breakpoints, and to launch the program. Also how
// long a request about the stopped program may take. Also how long an adapter has after its initialization to report it
// is ready before the launch, as gdb does. Also how long a build for debugging may take
#define CLI_DEBUG_STARTING 30000ULL
#define CLI_DEBUG_REQUEST_TIMEOUT_MS 10000ULL
#define CLI_DEBUG_EARLY 150ULL
#define CLI_DEBUG_BUILDING 300000ULL

// the name of the breakpoints a step from Python into C sets on the tree's native code
#define CLI_DEBUG_ACROSS "orior_across"

// An exception the adapter can stop on: its name to the adapter, its label, and whether it is on
typedef struct
{
    char filter[NAME_MAX_LEN];
    char label[NAME_MAX_LEN];
    int on;
} CliDebugFilter;

// A session as the window shows it: its number, its name, the toolchain that debugs it, and its language. Also the
// session that started it, the exceptions it can stop on, and what its adapter can do. Also the number of the process
// it debugs once the adapter reports it, and whether it steps backward and is a recorded run
typedef struct
{
    unsigned long long id;
    char name[PATH_MAX_LEN];
    char tool[NAME_MAX_LEN];
    char language[NAME_MAX_LEN];
    int has_parent;
    unsigned long long parent;
    CliDebugFilter filters[CLI_DEBUG_FILTERS];
    unsigned int filter_count;
    int conditions;
    int hits;
    int logs;
    int memory;
    int disassembly;
    int data;
    int exception_info;
    int has_process;
    unsigned int process;
    int step_back;
    int recorded;
} CliDebugInfo;

// A session's place: whether the code took it, whether the sessions list it, and its adapter's last event received.
// Also how many use it, with the session's own use one of them, and what it is. Also its adapter and the adapter's
// program, and its data breakpoints, which the code sets again whole with each one added. Also the breakpoints that the
// reader placed, and whether a data breakpoint goes through lldb's watchpoints, whose stops come at breakpoints of no
// such number. Also whether the code loaded orior's script into lldb, and the native session whose breakpoints of a
// step across go at the next stop. Also the process that the adapter reports it debugs, and whether the adapter
// reported its initialization
//
// Also where its events go. Also the threads that let the adapter go and take a step across's breakpoints away, and the
// session whose breakpoints they take. Also the tree that the code makes the session's start in. The two lists are
// movable cells at their max: a data breakpoint is NAME_MAX_LEN bytes, and a placed breakpoint is a number. The
// code reads them out by copy, and gives them and the tree back with the place
typedef struct
{
    int reserved;
    int list_entries;
    int adapter_ended;
    unsigned int users;
    CliDebugInfo info;
    Dap *dap;
    char program[PATH_MAX_LEN];
    const CarcerMovableEntry *data_cell;
    unsigned int data_count;
    unsigned int data_capacity;
    const CarcerMovableEntry *positioned_cell;
    unsigned int positioned_count;
    unsigned int positioned_capacity;
    embed_atomic_u32 watching;
    embed_atomic_u32 scripted;
    int has_across;
    unsigned long long across;
    embed_atomic_u64 pid;
    embed_atomic_u32 initialized;
    DebugSink sink;
    Thread provider;
    int releasing;
    Thread clearer;
    int clearing;
    unsigned long long cleared;
    JsonStored start;
} CliDebugSession;

// The sessions, the number that the next takes, and the wake for a session's adapter that reports its initialization.
// Only a job of the sessions reads and writes the places
typedef struct
{
    CliDebugSession sessions[CLI_DEBUG_SESSIONS];
    unsigned long long next;
    Wake wake;
} CliDebugWorkState;

// A request sent to an adapter: the line that its arguments go on, grown to them. Also the answer's body read as a tree
// taken to its size, and its root
typedef struct
{
    PlatformText args;
    Json json;
    unsigned int root;
} CliDebugAnswer;

struct CliDebugErrMsgCtx
{
    VerbaLinea *err_msg;
    const char *language;
    const char *ahead;
    Json *json_out;
    unsigned int *spec;
    char *tool;
    char *tool_id;
    char *program;
};

struct CliDebugErrMsgLanguageCtx
{
    VerbaLinea *err_msg;
    const char *language;
    const char *ahead;
    char *program;
    const char *root;
    const char *path;
    int *built;
};

struct CliDebugJsonCtx
{
    const Json *json;
    Json *to;
    unsigned int from;
    const char *const *names;
    const char *const *withs;
    unsigned int count;
    int numbered;
};

struct CliDebugSessionCtx
{
    CliDebugSession *session;
    VerbaLinea *err_msg;
    VerbaLinea *out;
    const char *file;
    const Json *json;
    unsigned int breakpoints;
};

struct CliDebugOutCtx
{
    VerbaLinea *out;
    const Json *json;
    unsigned int frame;
    DebugPathWritten named;
    const void *context;
};

struct CliDebugSessionCommandCtx
{
    CliDebugSession *session;
    const char *command;
    CliDebugAnswer *answer;
    unsigned long long wait;
    VerbaLinea *err_msg;
};

struct CliDebugJsonLanguageCtx
{
    const Json *json;
    const char *language;
    Json *to;
    unsigned int stepping;
    unsigned int arguments;
};

struct CliDebugTextCtx
{
    const char *text;
    unsigned long long size;
    unsigned char *out_bytes;
    unsigned long long capacity;
};

struct CliDebugSessionErrMsgCtx
{
    CliDebugSession *session;
    VerbaLinea *err_msg;
    VerbaLinea *out;
    const char *text;
};

struct CliDebugErrMsgProgramCtx
{
    VerbaLinea *err_msg;
    char *program;
    const CliProgram *made;
};

struct CliDebugJsonNodeCtx
{
    const Json *json;
    unsigned int node;
    long long *value;
};

struct CliDebugJsonNodeFallbackCtx
{
    const Json *json;
    unsigned int node;
    const char *fallback;
};

struct CliDebugJsonNodeValueU64sCtx
{
    const Json *json;
    unsigned int node;
    unsigned long long *value_u64s;
};

struct CliDebugInfoCtx
{
    const CliDebugInfo *info;
    VerbaLinea *out;
};

struct CliDebugErrMsgIdCtx
{
    VerbaLinea *err_msg;
    unsigned long long id;
};

struct CliDebugFileCtx
{
    const char *file;
    const char *language;
};

struct CliDebugCtx
{
    CliDebugSession *place;
};

// whether node `node` of `json` is a whole number, with it into `value` (debug_session.c)
int cli_debug_sign(const CliDebugJsonNodeCtx *args);
// whether node `node` of `json` is a whole number of at least 0, with it into `value` (debug_session.c)
int cli_debug_unsigned(const CliDebugJsonNodeValueU64sCtx *args);
// whether node `node` of `json` is true (debug_session.c)
int cli_debug_true(const CliDebugJsonNodeCtx *args);
// the text of a string node, `fallback` where it is none (debug_session.c)
const char *cli_debug_text(const CliDebugJsonNodeFallbackCtx *args);

typedef struct
{
    int (*debug_sign)(const CliDebugJsonNodeCtx *args);
    int (*debug_true)(const CliDebugJsonNodeCtx *args);
} CliDebugJsonNodeNs;
EMBED_TABLE_LAYOUT(CliDebugJsonNodeNs, debug_sign, debug_true);
EMBED_TABLE_STORAGE CliDebugJsonNodeNs cli_debug_json_node_internal EMBED_UNUSED = {
    .debug_sign = cli_debug_sign,
    .debug_true = cli_debug_true,
};

typedef struct
{
    int (*debug_unsigned)(const CliDebugJsonNodeValueU64sCtx *args);
} CliDebugJsonNodeValueU64sNs;
EMBED_TABLE_LAYOUT(CliDebugJsonNodeValueU64sNs, debug_unsigned);
EMBED_TABLE_STORAGE CliDebugJsonNodeValueU64sNs cli_debug_json_node_value_u_64s_internal EMBED_UNUSED = {
    .debug_unsigned = cli_debug_unsigned,
};

typedef struct
{
    const char *(*text)(const CliDebugJsonNodeFallbackCtx *args);
} CliDebugJsonNodeFallbackNs;
EMBED_TABLE_LAYOUT(CliDebugJsonNodeFallbackNs, text);
EMBED_TABLE_STORAGE CliDebugJsonNodeFallbackNs cli_debug_json_node_fallback_internal EMBED_UNUSED = {
    .text = cli_debug_text,
};

#endif
