// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// scripts_processes.c: the programs that a plugin asks orior to start (scripts_internal.h). The host gives the plugin a
// stand-in of each program at once, under a key of the host's own. Then it sends `process.start`. Then orior checks the
// start against the plugin's right `starts`, and the reader answers that right as each other right. Then orior starts
// the program at the tree's top.
//
// Each byte to and from the program goes through orior. Its output and its errors go to the host as the notification
// `orior/process` {key, stream, data} in base64, and its end as {key, exit}. `process.write` writes to its input,
// `process.close` closes its input, and `process.kill` ends its group. A program of a host that ends ends with it.
//
// Each program starts confined in its box (box_made), and each child of it runs in the same box
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/servers/lsp.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../text/base64.h"
#include "scripts_internal.h"

// The max programs that run for the plugins at once, and the max words of one program. Then the max bytes of one read
// of a program's output, which one notification carries
#define CLI_SCRIPTS_PROCESSES 16u
#define CLI_SCRIPTS_PROCESS_WORDS 64u
#define CLI_SCRIPTS_PROCESS_PIECE 32768u

typedef struct ScriptsProcess ScriptsProcess;

// one stream of a program that a reader reads: the program, and 1 for its errors or 0 for its output
typedef struct
{
    ScriptsProcess *process;
    unsigned int errors;
} ScriptsStream;

// The states of a program's place: free, taken by a start, running, and ended with its ends not yet closed
#define SCRIPTS_PROCESS_FREE 0u
#define SCRIPTS_PROCESS_STARTING 1u
#define SCRIPTS_PROCESS_RUNNING 2u
#define SCRIPTS_PROCESS_ENDED 3u

// One program that runs for a plugin. It holds the state of its place. Then it holds the plugin, the host that it
// reports to and the host's key of it, and the program itself. Then come its two readers and their streams. Last come
// how many readers still read, and how many uses of the program are under way
struct ScriptsProcess
{
    unsigned int state;
    char id[NAME_MAX_LEN];
    Lsp *host;
    unsigned long long key;
    PlatformProgram spawned;
    Thread readers[2];
    ScriptsStream streams[2];
    unsigned int reading;
    unsigned int uses;
};

// The programs, the ring of their jobs, and the wake of each use that ends. Only a job reads and writes the state, the
// readers and the uses of a place. A start writes the rest of a place while it holds the place in
// `SCRIPTS_PROCESS_STARTING`, before the readers start. The last reader of a program marks it ended and waits until
// its uses end. Only then does it close the program and free the place. Thus no use touches a program whose ends
// closed
static ScriptsProcess s_processes[CLI_SCRIPTS_PROCESSES];
static JobRing s_processes_jobs = JOB_RING_INIT(s_processes_jobs);
static Wake s_processes_wake = WAKE_INIT;

// One job on the programs: the place, the host and the key that the job looks for, and the state that it sets. Then
// the result as the job ends
typedef struct
{
    ScriptsProcess *process;
    const Lsp *host;
    unsigned long long key;
    unsigned int state;
    int result;
} ScriptsProcessesJob;

// the job of a use: the running program of the host and the key into `process` with its use counted, EMBED_NULL where
// none runs
static void processes_used_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsProcessesJob *const call = (ScriptsProcessesJob *)context;
    call->process = EMBED_NULL;
    for (unsigned int at = 0u; (call->process == EMBED_NULL) && (at < CLI_SCRIPTS_PROCESSES); at += 1u)
    {
        if ((s_processes[at].state == SCRIPTS_PROCESS_RUNNING) && (s_processes[at].host == call->host) &&
            (s_processes[at].key == call->key))
        {
            call->process = &s_processes[at];
            s_processes[at].uses += 1u;
        }
    }
}

// the job of the end of a use: the use of the place counted off
static void processes_let_go_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsProcessesJob *const call = (ScriptsProcessesJob *)context;
    call->process->uses -= 1u;
}

// the job of a claim: the first free place taken for a new program into `process`, EMBED_NULL where none is free
static void processes_claimed_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsProcessesJob *const call = (ScriptsProcessesJob *)context;
    call->process = EMBED_NULL;
    for (unsigned int at = 0u; (call->process == EMBED_NULL) && (at < CLI_SCRIPTS_PROCESSES); at += 1u)
    {
        if (s_processes[at].state == SCRIPTS_PROCESS_FREE)
        {
            call->process = &s_processes[at];
            s_processes[at].state = SCRIPTS_PROCESS_STARTING;
        }
    }
}

// the job of a move of state: the place's state set to `state`, and two readers set where the program runs
static void processes_state_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsProcessesJob *const call = (ScriptsProcessesJob *)context;
    if (call->state == SCRIPTS_PROCESS_RUNNING)
    {
        call->process->reading = 2u;
        call->process->uses = 0u;
    }
    call->process->state = call->state;
}

// the job of the end of a reader: the reader counted off, and the program marked ended where it was the last. The
// result is 1 where it was the last
static void processes_reader_ended_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsProcessesJob *const call = (ScriptsProcessesJob *)context;
    call->process->reading -= 1u;
    call->result = call->process->reading == 0u;
    if (call->result)
    {
        call->process->state = SCRIPTS_PROCESS_ENDED;
    }
}

// the job of a read of the uses: the result is how many uses of the place are under way
static void processes_uses_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    ScriptsProcessesJob *const call = (ScriptsProcessesJob *)context;
    call->result = (int)call->process->uses;
}

// the job of the end of a host: the group of each running program of the host ended
static void processes_host_ended_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const ScriptsProcessesJob *const call = (const ScriptsProcessesJob *)context;
    for (unsigned int at = 0u; at < CLI_SCRIPTS_PROCESSES; at += 1u)
    {
        if ((s_processes[at].state == SCRIPTS_PROCESS_RUNNING) && (s_processes[at].host == call->host))
        {
            EMBED_CALL(cols_internal.spawn_group_kill, ColsCtx, .spawned_read = &s_processes[at].spawned);
        }
    }
}

// the state of the place `process` set to `state` as a job of the programs
static void processes_state_set(ScriptsProcess *process, unsigned int state)
{
    ScriptsProcessesJob call = {process, EMBED_NULL, 0ULL, state, 0};
    job_ring_run(&s_processes_jobs, processes_state_job, &call);
}

typedef struct
{
    const Json *json;
    unsigned int args;
    unsigned int index;
    ScriptsProcess *process;
    const char *text;
    VerbaLinea *answer;
} ScriptsProcessesCtx;

// an answer of the error `text`, as the host rejects a call's promise with it
EMBED_INLINE void processes_refused(const ScriptsProcessesCtx *args)
{
    mmgr_line_put(args->answer, "{\"oriorError\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->answer,
               .text_bytes = (const unsigned char *)args->text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = ERR_MSG_MAX_LEN}));
    mmgr_line_put(args->answer, "}");
}

// the node at the place `index` of the call's args, JSON_NONE where the call has no such place
EMBED_INLINE unsigned int processes_arg(const ScriptsProcessesCtx *args)
{
    return EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                      .array = args->args, .index = args->index);
}

// the host's key at the place `index` of the call's args into `key`: 1, or 0 where it is no whole number. The tree
// keeps a number's text as the JSON writes it, ended by a 0
static int processes_key(const ScriptsProcessesCtx *args, unsigned long long *key)
{
    const unsigned int node =
        EMBED_CALL(processes_arg, ScriptsProcessesCtx, .json = args->json, .args = args->args, .index = args->index);
    const int number = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                  .node = node, .type = CFG_JSON_NUMBER);
    const char *const text = number ? args->json->text + args->json->node[node].text : EMBED_NULL;
    const char *end = text;
    *key = number ? cellul.to_ulong_in(&(TransfiguroCfg){.src = text, .end = &end, .base = 10u}) : 0ULL;
    return number && (end == text + args->json->node[node].length);
}

// One use of the running program of the host and the key, counted while it is under way. That is the bytes of a write,
// or its input closed where `kill` is 0, else its group ended. A write can wait on the program, and so the use runs
// outside the ring. 1 where the program runs and took the use
static int processes_used(const Lsp *host, unsigned long long key, const unsigned char *bytes, unsigned long long size,
                          int kill)
{
    ScriptsProcessesJob found = {EMBED_NULL, host, key, 0u, 0};
    job_ring_run(&s_processes_jobs, processes_used_job, &found);
    ScriptsProcess *const process = found.process;
    int done = process != EMBED_NULL;
    if ((process != EMBED_NULL) && (bytes != EMBED_NULL))
    {
        done = EMBED_CALL(pipe_handle_internal.spawn_write, PipeHandleCtx, .pipe_handle = process->spawned.in,
                          .bytes = bytes, .size = size);
    }
    else if ((process != EMBED_NULL) && kill)
    {
        EMBED_CALL(cols_internal.spawn_group_kill, ColsCtx, .spawned_read = &process->spawned);
    }
    else if (process != EMBED_NULL)
    {
        EMBED_CALL(spawned_internal.spawn_input_close, SpawnedCtx, .spawned = &process->spawned);
    }
    if (process != EMBED_NULL)
    {
        job_ring_run(&s_processes_jobs, processes_let_go_job, &found);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_processes_wake);
    }
    return done;
}

// one reader of a program ended and counted off, and the program marked ended where it was the last: 1 where it was
static int processes_reader_ended(ScriptsProcess *process)
{
    ScriptsProcessesJob call = {process, EMBED_NULL, 0ULL, 0u, 0};
    job_ring_run(&s_processes_jobs, processes_reader_ended_job, &call);
    return call.result;
}

// the wait of the last reader until each use of its program, which the reader marked ended, ends
static void processes_drained(ScriptsProcess *process)
{
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_processes_wake);
        ScriptsProcessesJob call = {process, EMBED_NULL, 0ULL, 0u, 0};
        job_ring_run(&s_processes_jobs, processes_uses_job, &call);
        if (call.result == 0)
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_processes_wake, .seen = seen);
    }
}

// one notification `orior/process` to the program's host, `text` its params
EMBED_INLINE void processes_notify(const ScriptsProcessesCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea unsent = {why, EMBED_SIZEOF(why), 0ULL};
    (void)EMBED_CALL(lsp_err_msg_length.notify, LspErrMsgLengthCfg, .lsp = args->process->host,
                     .method = "orior/process", .params = args->text,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}),
                     .err_msg = &unsent);
}

// The last reader of a program: its end waited on, the end sent to its host, the program let go and its place given
// back
static void processes_ended(ScriptsProcess *process)
{
    long long code = 0LL;
    code = EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &process->spawned, .code = &code);
    char text[96];
    VerbaLinea ended = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&ended, "{\"key\":");
    mmgr_line_decimal(&ended, process->key, 1u);
    mmgr_line_put(&ended, ",\"exit\":");
    if (code < 0LL)
    {
        mmgr_line_put(&ended, "null");
    }
    else
    {
        // an exit code that is not negative converts exactly
        mmgr_line_decimal(&ended, (unsigned long long)code, 1u);
    }
    mmgr_line_put(&ended, "}");
    if (mmgr_line_finish(&ended) != 0ULL)
    {
        EMBED_CALL(processes_notify, ScriptsProcessesCtx, .process = process, .text = text);
    }
    // no use that starts after the mark finds the program, and the wait outlasts each use that began before it
    processes_drained(process);
    EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &process->spawned);
    EMBED_CALL(lsp_context.unref, LspContextCfg, .lsp = process->host);
    processes_state_set(process, SCRIPTS_PROCESS_FREE);
}

// One reader of a program: each piece of its stream sent to the host in base64 as it comes, until the stream ends.
// The last reader to end ends the program.
//
// No caller waits for a reader, and the read blocks while the program runs. Thus the reader reads each piece onto its
// own stack with no pass of the pool, and the send of each piece takes a pass. Where the pool refuses a pass, the
// process ends. The last reader then only marks its program ended, and it waits for no use
static void processes_read(void *context)
{
    const ScriptsStream *const stream = (const ScriptsStream *)context;
    ScriptsProcess *const process = stream->process;
    const unsigned long long pipe = stream->errors ? process->spawned.err : process->spawned.out;
    char piece[CLI_SCRIPTS_PROCESS_PIECE];
    const unsigned long long capacity = ((CLI_SCRIPTS_PROCESS_PIECE / 3ULL) + 1ULL) * 4ULL + 96ULL;
    // the text that the reader sends is a temporary cell, which it takes as it starts and gives back as it ends
    PlatformPoolPass pass;
    int open = platform_pool_pass_entered(&pass);
    char *const text = open ? g_platform_guard->temporary_buf_alloc(capacity, g_scripts_owner) : EMBED_NULL;
    if (open)
    {
        platform_pool_pass_left(&pass);
    }
    unsigned long long got = (text != EMBED_NULL)
                                 ? EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx,
                                              .pipe_handle = pipe, .piece = piece, .capacity = EMBED_SIZEOF(piece))
                                 : 0ULL;
    while (open && (got != 0ULL))
    {
        open = platform_pool_pass_entered(&pass);
        if (!open)
        {
            break;
        }
        VerbaLinea params_line = mmgr_line_over(text, capacity);
        mmgr_line_put(&params_line, "{\"key\":");
        mmgr_line_decimal(&params_line, process->key, 1u);
        mmgr_line_put(&params_line,
                      stream->errors ? ",\"stream\":\"stderr\",\"data\":\"" : ",\"stream\":\"stdout\",\"data\":\"");
        EMBED_CALL(cli_base64_table.base64, CliBase64Cfg, .out = &params_line, .bytes = (const unsigned char *)piece,
                   .size = got);
        mmgr_line_put(&params_line, "\"}");
        if (mmgr_line_finish(&params_line) != 0ULL)
        {
            EMBED_CALL(processes_notify, ScriptsProcessesCtx, .process = process, .text = text);
        }
        platform_pool_pass_left(&pass);
        got = EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx, .pipe_handle = pipe,
                         .piece = piece, .capacity = EMBED_SIZEOF(piece));
    }
    open = open && platform_pool_pass_entered(&pass);
    if (open)
    {
        g_platform_guard->buf_release(text, g_scripts_owner);
    }
    if (processes_reader_ended(process) && open)
    {
        processes_ended(process);
    }
    if (open)
    {
        platform_pool_pass_left(&pass);
    }
}

void cli_scripts_process_start(const CliScriptsProcessCtx *args)
{
    unsigned long long key = 0ULL;
    const char *const program = EMBED_CALL(
        json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
        .node = EMBED_CALL(processes_arg, ScriptsProcessesCtx, .json = args->json, .args = args->args, .index = 0u),
        .length_pointer = EMBED_NULL);
    const unsigned int listed =
        EMBED_CALL(processes_arg, ScriptsProcessesCtx, .json = args->json, .args = args->args, .index = 1u);
    if ((program == EMBED_NULL) || (args->root == EMBED_NULL) ||
        !processes_key(&(ScriptsProcessesCtx){.json = args->json, .args = args->args, .index = 3u}, &key))
    {
        EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
                   .text = command_line_message((args->root == EMBED_NULL) ? "scripts-processes.no-project-open"
                                                                           : "scripts-processes.no-program-or-key"));
        return;
    }
    // the program, then each word of the list, then the EMBED_NULL that ends the words
    const char *words[CLI_SCRIPTS_PROCESS_WORDS + 2u];
    words[0] = program;
    unsigned int count = 1u;
    unsigned int node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                                   .array = listed, .index = 0u);
    while ((node != JSON_NONE) && (count <= CLI_SCRIPTS_PROCESS_WORDS))
    {
        words[count] = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                                  .node = node, .length_pointer = EMBED_NULL);
        if (words[count] == EMBED_NULL)
        {
            EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
                       .text = command_line_message("scripts-processes.argument-start-not-string"));
            return;
        }
        node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                          .array = listed, .index = count);
        count += 1u;
    }
    if (node != JSON_NONE)
    {
        EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
                   .text = command_line_message("scripts-processes.start-too-many-arguments"));
        return;
    }
    words[count] = EMBED_NULL;
    ScriptsProcessesJob claimed = {EMBED_NULL, EMBED_NULL, 0ULL, 0u, 0};
    job_ring_run(&s_processes_jobs, processes_claimed_job, &claimed);
    ScriptsProcess *const process = claimed.process;
    if (process == EMBED_NULL)
    {
        EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
                   .text = command_line_message("scripts-processes.no-more-programs-run"));
        return;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = process->id, .src = args->id, .cap = NAME_MAX_LEN});
    process->host = args->lsp;
    process->key = key;
    memor.set(&(MemoriaCfg){.dst = &process->spawned, .val = 0, .bytes = EMBED_SIZEOF(process->spawned)});
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    // the box is temporary: the child reads it as it starts, and the start gives it back
    SystemCallsBox *const box = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(SystemCallsBox), g_scripts_owner);
    char name[NAME_MAX_LEN];
    VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
    mmgr_line_put(&named, args->id);
    mmgr_line_put(&named, "_");
    mmgr_line_decimal(&named, key, 1u);
    const int boxed = (mmgr_line_finish(&named) != 0ULL) && (box != EMBED_NULL) &&
                      box_made(args->root, program, name, EMBED_NULL, box, &err_msg);
    const PlatformSetting temporary[3] = {{"TMPDIR", boxed ? box->cache : EMBED_NULL},
                                          {"TMP", boxed ? box->cache : EMBED_NULL},
                                          {"TEMP", boxed ? box->cache : EMBED_NULL}};
    const int spawned =
        boxed && EMBED_CALL(words_err_msg_internal.spawn_feed, WordsErrMsgCtx, .spawned = &process->spawned,
                            .words = words, .folder = args->root, .settings = temporary, .count = 3u, .detached = 1,
                            .confined = 1, .box = &box->box, .err_msg = &err_msg);
    g_platform_guard->buf_release(box, g_scripts_owner);
    if (!spawned)
    {
        // no use found the place, which was in `SCRIPTS_PROCESS_STARTING`
        processes_state_set(process, SCRIPTS_PROCESS_FREE);
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer, .text = why);
        return;
    }
    EMBED_CALL(lsp_context.ref, LspContextCfg, .lsp = args->lsp);
    // the program runs before its readers start, so that the last of them finds it running at its end
    processes_state_set(process, SCRIPTS_PROCESS_RUNNING);
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        process->streams[at] = (ScriptsStream){process, at};
        process->readers[at] = (Thread){processes_read, &process->streams[at], 0u};
        if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &process->readers[at]))
        {
            // a stream with no reader ends the program, and the reader that started ends it in turn
            EMBED_CALL(cols_internal.spawn_group_kill, ColsCtx, .spawned_read = &process->spawned);
            if (processes_reader_ended(process))
            {
                processes_ended(process);
            }
        }
    }
    mmgr_line_put(args->answer, "null");
}

void cli_scripts_process_write(const CliScriptsProcessCtx *args)
{
    unsigned long long key = 0ULL;
    unsigned long long length = 0ULL;
    const char *const data = EMBED_CALL(
        json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
        .node = EMBED_CALL(processes_arg, ScriptsProcessesCtx, .json = args->json, .args = args->args, .index = 1u),
        .length_pointer = &length);
    if ((data == EMBED_NULL) || !processes_key(&(ScriptsProcessesCtx){.json = args->json, .args = args->args}, &key))
    {
        EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
                   .text = command_line_message("scripts-processes.write-no-key-no"));
        return;
    }
    const unsigned long long capacity = ((length / 4ULL) + 1ULL) * 3ULL;
    unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(capacity, g_scripts_owner);
    unsigned long long size = 0ULL;
    const int decoded =
        (bytes != EMBED_NULL) && EMBED_CALL(cli_base64_text.unbase64, CliBase64TextCfg, .text = data, .length = length,
                                            .out_bytes = bytes, .capacity = capacity, .size_pointer = &size);
    const int written = decoded && processes_used(args->lsp, key, bytes, size, 0);
    g_platform_guard->buf_release(bytes, g_scripts_owner);
    if (written)
    {
        mmgr_line_put(args->answer, "null");
        return;
    }
    EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
               .text =
                   command_line_message(!decoded ? "scripts-processes.not-base64" : "scripts-processes.input-refused"));
}

// the program of the call's key: its input closed where `kill` is 0, else its whole group ended. null, or the reason
static void processes_handled(const CliScriptsProcessCtx *args, int kill)
{
    unsigned long long key = 0ULL;
    const int done = processes_key(&(ScriptsProcessesCtx){.json = args->json, .args = args->args}, &key) &&
                     processes_used(args->lsp, key, EMBED_NULL, 0ULL, kill);
    if (!done)
    {
        EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
                   .text = command_line_message("scripts-processes.no-such-program-runs"));
        return;
    }
    mmgr_line_put(args->answer, "null");
}

void cli_scripts_process_close(const CliScriptsProcessCtx *args)
{
    processes_handled(args, 0);
}

void cli_scripts_process_kill(const CliScriptsProcessCtx *args)
{
    processes_handled(args, 1);
}

void cli_scripts_processes_end(const Lsp *host)
{
    // every running program of the host, its group ended inside one job. The end of a group waits on no program
    ScriptsProcessesJob call = {EMBED_NULL, host, 0ULL, 0u, 0};
    job_ring_run(&s_processes_jobs, processes_host_ended_job, &call);
}
