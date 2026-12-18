// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_internal.h: what the debug sources share. That is the sessions, each in a place of its own, the adapter that
// each connects to, and what each is. Also the marks that the code reads its stops by
#ifndef DEBUG_INTERNAL_H
#define DEBUG_INTERNAL_H
#include "../builds/compile_db.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/debug/debug.h"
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
#define CLI_DEBUG_SESSIONS CLI_DAPS_MAX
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
    char filter[CLI_NAME_MAX_LEN];
    char label[CLI_NAME_MAX_LEN];
    int on;
} CliDebugFilter;

// A session as the window shows it: its number, its name, the toolchain that debugs it, and its language. Also the
// session that started it, the exceptions it can stop on, and what its adapter can do. Also the number of the process
// it debugs once the adapter reports it, and whether it steps backward and is a recorded run
typedef struct
{
    unsigned long long id;
    char name[CLI_PATH_MAX_LEN];
    char tool[CLI_NAME_MAX_LEN];
    char language[CLI_NAME_MAX_LEN];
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
// movable cells at their max: a data breakpoint is CLI_NAME_MAX_LEN bytes, and a placed breakpoint is a number. The
// code reads them out by copy, and gives them and the tree back with the place
typedef struct
{
    int reserved;
    int list_entries;
    int adapter_ended;
    unsigned int users;
    CliDebugInfo info;
    CliDap *dap;
    char program[CLI_PATH_MAX_LEN];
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
    CliDebugSink sink;
    CliThread provider;
    int releasing;
    CliThread clearer;
    int clearing;
    unsigned long long cleared;
    CliJsonStored start;
} CliDebugSession;

// The sessions, the number that the next takes, and the wake for a session's adapter that reports its initialization.
// Only a job of the sessions reads and writes the places
typedef struct
{
    CliDebugSession sessions[CLI_DEBUG_SESSIONS];
    unsigned long long next;
    CliWake wake;
} CliDebugWorkState;

extern CliDebugWorkState g_cli_debug;
// `run` with `context` run as one job of the sessions, after the jobs pushed before it, and returned from as it
// ends. A job that runs a job of the sessions runs it at once (debug_session.c)
void cli_debug_run(void (*run)(void *context), void *context);

// A request sent to an adapter: the line that its arguments go on, grown to them. Also the answer's body read as a tree
// taken to its size, and its root
typedef struct
{
    PlatformText args;
    CliJson json;
    unsigned int root;
} CliDebugAnswer;

// a request's work state, taken with its arguments empty for writes into `answer`. The call waits while every one is in
// use (debug_session.c)
CliDebugAnswer *cli_debug_answer_alloc(void);
// the command `command` sent to the session taken with those arguments, an empty object where the caller wrote none.
// The call waits up to `wait` milliseconds for the answer and reads it. 1, or 0 with why given (debug_session.c)
int cli_debug_request(const CliDebugSessionCommandCtx *args);
// the work state given back (debug_session.c)
void cli_debug_answer_free(const CliDebugSessionCommandCtx *args);

// session `id` listed, taken for a request, with its adapter referenced. Returns NULL with `"that session has ended"`
// given where the sessions do not list it (debug_session.c)
CliDebugSession *cli_debug_alloc(const CliDebugErrMsgIdCtx *args);
// a session taken, let go, and its adapter given back. Where that was the last use of a session that the sessions no
// longer list, and whose adapter ended, the code frees its place (debug_session.c)
void cli_debug_let_go(const CliDebugSessionErrMsgCtx *args);
// a free place taken for a session, NULL where every one is in use (debug_session.c)
CliDebugSession *cli_debug_position(void);
// a session's two lists' cells released and the lists empty
void cli_debug_lists_released(const CliDebugSessionErrMsgCtx *args);
// the code writes what a session is, as the window reads it (debug_session.c)
void cli_debug_info_write(const CliDebugInfoCtx *args);
// the native session debugging the same process as Python session `id`, taken, NULL where there is none
CliDebugSession *cli_debug_native_get(const CliDebugErrMsgIdCtx *args);

// the breakpoints of `file` of the array `breakpoints` of `json`, set through a session taken. The code keeps the
// number of each placed one, and writes each line and whether it is bound into `out` as pairs. 1, or 0 with why given
// (debug_session.c)
int cli_debug_set(const CliDebugSessionCtx *args);

// whether node `node` of `json` is a whole number, with it into `value` (debug_arguments.c)
int cli_debug_sign(const CliDebugJsonNodeCtx *args);
// whether node `node` of `json` is a whole number of at least 0, with it into `value` (debug_arguments.c)
int cli_debug_unsigned(const CliDebugJsonNodeValueU64sCtx *args);
// whether node `node` of `json` is true (debug_arguments.c)
int cli_debug_true(const CliDebugJsonNodeCtx *args);
// the text of a string node, `fallback` where it is none (debug_arguments.c)
const char *cli_debug_text(const CliDebugJsonNodeFallbackCtx *args);
// whether a session in `language` debugs the file at `file` (debug_arguments.c)
int cli_debug_allocs(const CliDebugFileCtx *args);
// the `bytes` from base64, `size` of them, into `out`, sized for `capacity`. Returns their count (debug_arguments.c)
unsigned long long cli_debug_base64(const CliDebugTextCtx *args);
// the node `from` of `json` made in `to`, with each "{name}" in its strings filled in from `names` and `withs`, `count`
// of them. Where `numbered`, each string of digits alone becomes a number (debug_arguments.c)
unsigned int cli_debug_fill(const CliDebugJsonCtx *args);
// the arguments that set the steps for a session in `language`, put in the object `arguments` of `to` as the object
// `stepping` of `json` gives them (debug_arguments.c)
void cli_debug_step_arguments(const CliDebugJsonLanguageCtx *args);
// the breakpoints of the array `breakpoints` of `json`, written as the protocol writes them (debug_arguments.c)
void cli_debug_breakpoints_write(const CliDebugSessionCtx *args);
// the stack frame at node `frame` of an adapter's answer written as the window reads it, `{"id", "name", "path",
// "line", "col", "ip"}`, its line and column counted from 0 and its path written by `named` (debug_requests.c)
void cli_debug_frame_write(const CliDebugOutCtx *args);

// the adapter for `language` that the code finds, with the toolchain that `ahead` names tried first. Its spec goes into
// `json` from the manifest. Its node goes into `spec`, the toolchain's name and id each into a place of
// CLI_NAME_MAX_LEN, and the program's path into one of CLI_PATH_MAX_LEN. A toolchain whose name or id passes its place
// is no candidate. 1, or 0 with why given (debug_find.c)
int cli_debug_adapter(const CliDebugErrMsgCtx *args);
// the program that a CMake or Meson build makes from `made`, built as that build builds it, into `program`
// (debug_find.c)
int cli_debug_build_program(const CliDebugErrMsgProgramCtx *args);
// the file at `path` built for debugging where its language needs a build. The toolchain that `ahead` names builds it
// where it can, else the first one found. The program goes into `program`. Returns 1 with `built` set, or 1 with it
// clear for a language that runs from its source. Else 0 with why given (debug_find.c)
int cli_debug_build(const CliDebugErrMsgLanguageCtx *args);

// an adapter's event received for the session in place `context`. A stop at a breakpoint that the reader did not place,
// in a session whose data breakpoints are lldb's watchpoints, is a data breakpoint's stop. The code reports it as that
// (debug_events.c)
void cli_debug_event(void *context, const char *event, const char *body, unsigned long long size);
// the `text` run as a command of lldb's own in the session taken, with what it prints into `out`. 1, or 0 with why
// given, and the answer's text reports a command that failed (debug_step.c)
int cli_debug_lldb_command(const CliDebugSessionErrMsgCtx *args);
// orior's script loaded into lldb in the session taken, once (debug_step.c)
int cli_debug_lldb_script(const CliDebugSessionErrMsgCtx *args);

// orior's script in lldb (debug_lldb.c)
extern const char g_cli_debug_lldb_script[];

struct CliDebugErrMsgCtx
{
    VerbaLinea *err_msg;
    const char *language;
    const char *ahead;
    CliJson *json_out;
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
    const CliJson *json;
    CliJson *to;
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
    const CliJson *json;
    unsigned int breakpoints;
};

struct CliDebugOutCtx
{
    VerbaLinea *out;
    const CliJson *json;
    unsigned int frame;
    CliDebugPathWritten named;
    void *context;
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
    const CliJson *json;
    const char *language;
    CliJson *to;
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
    const CliJson *json;
    unsigned int node;
    long long *value;
};

struct CliDebugJsonNodeFallbackCtx
{
    const CliJson *json;
    unsigned int node;
    const char *fallback;
};

struct CliDebugJsonNodeValueU64sCtx
{
    const CliJson *json;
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

#endif
