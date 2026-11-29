// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// scripts_processes.c: the programs that a plugin asks orior to start (scripts_internal.h). The host gives the plugin a
// stand-in of each program at once, under a key of the host's own. Then it sends `process.start`. Then orior checks the
// start against the plugin's right `starts`, and the reader answers that right as each other right. Then orior starts
// the program at the tree's top.
//
// Each byte to and from the program goes through orior. Its output and its errors go to the host as the notification
// `orior/process` {key, stream, data} in base64, and its end as {key, exit}. `process.write` writes to its input,
// `process.close` closes its input, and `process.kill` ends its group. A program of a host that ends ends with it.
//
// Each program starts confined in its box (cli_box_made), and each child of it runs in the same box
#include "../command_line/serial.h"
#include "../command_line/pool.h"
#include "../servers/lsp.h"
#include "../text/base64.h"
#include "../text/json_tree.h"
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

// One program that runs for a plugin. It holds whether it holds its place and whether it ended. Then it holds the
// plugin, the host that it reports to and the host's key of it, and the program itself. Last come its two readers,
// their streams, and how many readers still read
struct ScriptsProcess
{
    int used;
    int ended;
    char id[CLI_NAME_MAX_LEN];
    CliLsp *host;
    unsigned long long key;
    PlatformProgram spawned;
    CliThread readers[2];
    ScriptsStream streams[2];
    unsigned int reading;
};

// The programs, the state of one owner (serial.h). Each read and write of the table, of a program's end and of its
// program runs on the owner's thread. A reader reads its stream on its own thread, and calls the owner at its end
static ScriptsProcess s_processes[CLI_SCRIPTS_PROCESSES];
static CliSerial s_processes_owner = CLI_SERIAL_INIT(s_processes_owner);

typedef struct
{
    const CliJson *json;
    unsigned int args;
    unsigned int index;
    CliLsp *host;
    unsigned long long key;
    ScriptsProcess *process;
    const char *text;
    VerbaLinea *answer;
} ScriptsProcessesCtx;

// an answer of the error `text`, as the host rejects a call's promise with it
EMBED_INLINE void processes_refused(const ScriptsProcessesCtx *args)
{
    mmgr_line_put(args->answer, "{\"oriorError\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->answer,
               .text_bytes = (const unsigned char *)args->text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_ERR_MSG_MAX_LEN}));
    mmgr_line_put(args->answer, "}");
}

// the node at the place `index` of the call's args, CLI_JSON_NONE where the call has no such place
EMBED_INLINE unsigned int processes_arg(const ScriptsProcessesCtx *args)
{
    return EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = args->json,
                      .array = args->args, .index = args->index);
}

// the host's key at the place `index` of the call's args into `key`: 1, or 0 where it is no whole number. The tree
// keeps a number's text as the JSON writes it, ended by a 0
static int processes_key(const ScriptsProcessesCtx *args, unsigned long long *key)
{
    const unsigned int node =
        EMBED_CALL(processes_arg, ScriptsProcessesCtx, .json = args->json, .args = args->args, .index = args->index);
    const int number = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = args->json,
                                  .node = node, .type = CFG_JSON_NUMBER);
    const char *const text = number ? args->json->text + args->json->node[node].text : NULL;
    const char *end = text;
    *key = number ? cellul.to_ulong_in(&(TransfiguroCfg){.src = text, .end = &end, .base = 10u}) : 0ULL;
    return number && (end == text + args->json->node[node].length);
}

// The program of the host `host` under the key `key` that has not ended, NULL where none runs. The owner alone calls
// this
EMBED_INLINE ScriptsProcess *processes_found(const ScriptsProcessesCtx *args)
{
    ScriptsProcess *found = NULL;
    for (unsigned int at = 0u; (found == NULL) && (at < CLI_SCRIPTS_PROCESSES); at += 1u)
    {
        found = (s_processes[at].used && (s_processes[at].host == args->host) && (s_processes[at].key == args->key))
                    ? &s_processes[at]
                    : NULL;
    }
    return ((found != NULL) && found->ended) ? NULL : found;
}

// One read or write of the programs, given to the owner: the host and the key that it names, and the program. Then
// the bytes of a write, whether to kill, and what the call found
typedef struct
{
    const CliLsp *host;
    unsigned long long key;
    ScriptsProcess *process;
    const unsigned char *bytes;
    unsigned long long size;
    int kill;
    int done;
} ScriptsProcessesOwn;

// the first free place claimed for a new program, on the thread of the owner
static void processes_claimed_owned(void *context)
{
    // Explicit cast reads the context as the claim that the caller gave
    ScriptsProcessesOwn *const own = (ScriptsProcessesOwn *)context;
    ScriptsProcess *process = NULL;
    for (unsigned int at = 0u; (process == NULL) && (at < CLI_SCRIPTS_PROCESSES); at += 1u)
    {
        process = s_processes[at].used ? NULL : &s_processes[at];
    }
    if (process != NULL)
    {
        process->used = 1;
        process->ended = 0;
    }
    own->process = process;
}

// the place of a program given back, on the thread of the owner
static void processes_unclaimed_owned(void *context)
{
    // Explicit cast reads the context as the program that the caller gave
    ScriptsProcessesOwn *const own = (ScriptsProcessesOwn *)context;
    own->process->used = 0;
}

// one reader of a program ended, on the thread of the owner: 1 into `done` where it was the last
static void processes_reader_ended_owned(void *context)
{
    // Explicit cast reads the context as the program that the caller gave
    ScriptsProcessesOwn *const own = (ScriptsProcessesOwn *)context;
    own->process->reading -= 1u;
    own->done = own->process->reading == 0u;
}

// a program marked as ended and let go, on the thread of the owner
static void processes_closed_owned(void *context)
{
    // Explicit cast reads the context as the program that the caller gave
    ScriptsProcessesOwn *const own = (ScriptsProcessesOwn *)context;
    own->process->ended = 1;
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &own->process->spawned);
}

// The bytes of a write given to the program of the host and the key, on the thread of the owner. 1 into `done` where
// the program took them
static void processes_written_owned(void *context)
{
    // Explicit cast reads the context as the write that the caller gave
    ScriptsProcessesOwn *const own = (ScriptsProcessesOwn *)context;
    // Explicit cast drops the qualifier of the host, which the search only compares
    ScriptsProcess *const process =
        EMBED_CALL(processes_found, ScriptsProcessesCtx, .host = (CliLsp *)(uintptr_t)own->host, .key = own->key);
    own->done = (process != NULL) && EMBED_CALL(cli_pipe_handle_internal.spawn_write, CliPipeHandleCtx,
                                                .pipe_handle = process->spawned.in, .bytes = own->bytes,
                                                .size = own->size);
}

// the program of the host and the key, its input closed or its group ended, on the thread of the owner: 1 into `done`
// where it runs
static void processes_handled_owned(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    ScriptsProcessesOwn *const own = (ScriptsProcessesOwn *)context;
    // Explicit cast drops the qualifier of the host, which the search only compares
    ScriptsProcess *const process =
        EMBED_CALL(processes_found, ScriptsProcessesCtx, .host = (CliLsp *)(uintptr_t)own->host, .key = own->key);
    own->done = process != NULL;
    if (process == NULL)
    {
        return;
    }
    if (own->kill)
    {
        EMBED_CALL(cli_cols_internal.spawn_group_kill, CliColsCtx, .spawned_read = &process->spawned);
    }
    else
    {
        EMBED_CALL(cli_spawned_internal.spawn_input_close, CliSpawnedCtx, .spawned = &process->spawned);
    }
}

// every program of the host that has not ended, its group ended, on the thread of the owner
static void processes_host_ended_owned(void *context)
{
    // Explicit cast reads the context as the host that the caller gave
    const ScriptsProcessesOwn *const own = (const ScriptsProcessesOwn *)context;
    for (unsigned int at = 0u; at < CLI_SCRIPTS_PROCESSES; at += 1u)
    {
        ScriptsProcess *const process = &s_processes[at];
        if (process->used && (process->host == own->host) && !process->ended)
        {
            EMBED_CALL(cli_cols_internal.spawn_group_kill, CliColsCtx, .spawned_read = &process->spawned);
        }
    }
}

// one notification `orior/process` to the program's host, `text` its params
EMBED_INLINE void processes_told(const ScriptsProcessesCtx *args)
{
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea unsent = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(cli_lsp_err_msg_length.notify, CliLspErrMsgLengthCfg, .lsp = args->process->host,
                     .method = "orior/process", .params = args->text,
                     .length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = CLI_POOL_BYTES}),
                     .err_msg = &unsent);
}

// The last reader of a program: its end waited on, the end sent to its host, the program let go and its place given
// back
static void processes_ended(ScriptsProcess *process)
{
    long long code = 0LL;
    code = EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &process->spawned, .code = &code);
    char text[96];
    VerbaLinea ended = {text, sizeof(text), 0ULL};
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
        EMBED_CALL(processes_told, ScriptsProcessesCtx, .process = process, .text = text);
    }
    ScriptsProcessesOwn own = {.process = process};
    cli_serial_run(&s_processes_owner, processes_closed_owned, &own);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = process->host);
    cli_serial_run(&s_processes_owner, processes_unclaimed_owned, &own);
}

// One reader of a program: each piece of its stream sent to the host in base64 as it comes, until the stream ends.
// The last reader to end ends the program
static void processes_read(void *context)
{
    const ScriptsStream *const stream = (const ScriptsStream *)context;
    ScriptsProcess *const process = stream->process;
    const unsigned long long pipe = stream->errors ? process->spawned.err : process->spawned.out;
    // the cells are temporary: the reader takes them as it starts and gives them back as it ends
    char *const piece = g_platform_guard->temporary_buf_alloc(CLI_SCRIPTS_PROCESS_PIECE, g_cli_scripts_owner);
    const unsigned long long capacity = ((CLI_SCRIPTS_PROCESS_PIECE / 3ULL) + 1ULL) * 4ULL + 96ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(capacity, g_cli_scripts_owner);
    unsigned long long got = ((piece != NULL) && (text != NULL))
                                 ? EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                                              .pipe_handle = pipe, .piece = piece,
                                              .capacity = CLI_SCRIPTS_PROCESS_PIECE)
                                 : 0ULL;
    while (got != 0ULL)
    {
        VerbaLinea told = mmgr_line_over(text, capacity);
        mmgr_line_put(&told, "{\"key\":");
        mmgr_line_decimal(&told, process->key, 1u);
        mmgr_line_put(&told, stream->errors ? ",\"stream\":\"stderr\",\"data\":\"" : ",\"stream\":\"stdout\",\"data\":\"");
        EMBED_CALL(cli_base64_table.base64, CliBase64Cfg, .out = &told, .bytes = (const unsigned char *)piece,
                   .size = got);
        mmgr_line_put(&told, "\"}");
        if (mmgr_line_finish(&told) != 0ULL)
        {
            EMBED_CALL(processes_told, ScriptsProcessesCtx, .process = process, .text = text);
        }
        got = EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx, .pipe_handle = pipe,
                         .piece = piece, .capacity = CLI_SCRIPTS_PROCESS_PIECE);
    }
    g_platform_guard->persistent_buf_release(text, g_cli_scripts_owner);
    g_platform_guard->persistent_buf_release(piece, g_cli_scripts_owner);
    ScriptsProcessesOwn own = {.process = process};
    cli_serial_run(&s_processes_owner, processes_reader_ended_owned, &own);
    if (own.done)
    {
        processes_ended(process);
    }
}

void cli_scripts_process_start(const CliScriptsProcessCtx *args)
{
    unsigned long long key = 0ULL;
    const char *const program = EMBED_CALL(
        cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
        .node = EMBED_CALL(processes_arg, ScriptsProcessesCtx, .json = args->json, .args = args->args, .index = 0u),
        .length_pointer = NULL);
    const unsigned int listed =
        EMBED_CALL(processes_arg, ScriptsProcessesCtx, .json = args->json, .args = args->args, .index = 1u);
    if ((program == NULL) || (args->root == NULL) ||
        !processes_key(&(ScriptsProcessesCtx){.json = args->json, .args = args->args, .index = 3u}, &key))
    {
        EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
                   .text = (args->root == NULL) ? "no tree is open" : "the start names no program or no key");
        return;
    }
    // the program, then each word of the list, then the NULL that ends the words
    const char *words[CLI_SCRIPTS_PROCESS_WORDS + 2u];
    words[0] = program;
    unsigned int count = 1u;
    unsigned int node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                   .json_read = args->json, .array = listed, .index = 0u);
    while ((node != CLI_JSON_NONE) && (count <= CLI_SCRIPTS_PROCESS_WORDS))
    {
        words[count] = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                  .json_read = args->json, .node = node, .length_pointer = NULL);
        if (words[count] == NULL)
        {
            EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
                       .text = "a word of the start is no string");
            return;
        }
        node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = args->json,
                          .array = listed, .index = count);
        count += 1u;
    }
    if (node != CLI_JSON_NONE)
    {
        EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
                   .text = "the start has more words than orior takes");
        return;
    }
    words[count] = NULL;
    ScriptsProcessesOwn claim = {0};
    cli_serial_run(&s_processes_owner, processes_claimed_owned, &claim);
    ScriptsProcess *const process = claim.process;
    if (process == NULL)
    {
        EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
                   .text = "no more programs run for the plugins at once");
        return;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = process->id, .src = args->id, .cap = CLI_NAME_MAX_LEN});
    process->host = args->lsp;
    process->key = key;
    memor.set(&(MemoriaCfg){.dst = &process->spawned, .val = 0, .bytes = sizeof(process->spawned)});
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // the box is temporary: the child reads it as it starts, and the start gives it back
    CliBox *const box = g_platform_guard->temporary_buf_alloc(sizeof(CliBox), g_cli_scripts_owner);
    char name[CLI_NAME_MAX_LEN];
    VerbaLinea named = {name, sizeof(name), 0ULL};
    mmgr_line_put(&named, args->id);
    mmgr_line_put(&named, "_");
    mmgr_line_decimal(&named, key, 1u);
    const int boxed = (mmgr_line_finish(&named) != 0ULL) && (box != NULL) &&
                      cli_box_made(args->root, program, name, NULL, box, &err_msg);
    const PlatformSetting temporary[3] = {
        {"TMPDIR", boxed ? box->cache : NULL}, {"TMP", boxed ? box->cache : NULL}, {"TEMP", boxed ? box->cache : NULL}};
    const int spawned =
        boxed && EMBED_CALL(cli_words_err_msg_internal.spawn_feed, CliWordsErrMsgCtx, .spawned = &process->spawned,
                            .words = words, .folder = args->root, .settings = temporary, .count = 3u, .detached = 1,
                            .confined = 1, .box = &box->box, .err_msg = &err_msg);
    g_platform_guard->persistent_buf_release(box, g_cli_scripts_owner);
    if (!spawned)
    {
        cli_serial_run(&s_processes_owner, processes_unclaimed_owned, &claim);
        (void)mmgr_line_finish(&err_msg);
        EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer, .text = why);
        return;
    }
    EMBED_CALL(cli_lsp_context.ref, CliLspContextCfg, .lsp = args->lsp);
    process->reading = 2u;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        process->streams[at] = (ScriptsStream){process, at};
        process->readers[at] = (CliThread){processes_read, &process->streams[at], 0u};
        if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &process->readers[at]))
        {
            // a stream with no reader ends the program, and the reader that started ends it in turn
            EMBED_CALL(cli_cols_internal.spawn_group_kill, CliColsCtx, .spawned_read = &process->spawned);
            ScriptsProcessesOwn own = {.process = process};
            cli_serial_run(&s_processes_owner, processes_reader_ended_owned, &own);
            if (own.done)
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
        cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
        .node = EMBED_CALL(processes_arg, ScriptsProcessesCtx, .json = args->json, .args = args->args, .index = 1u),
        .length_pointer = &length);
    if ((data == NULL) || !processes_key(&(ScriptsProcessesCtx){.json = args->json, .args = args->args}, &key))
    {
        EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
                   .text = "the write names no key or no bytes");
        return;
    }
    const unsigned long long capacity = ((length / 4ULL) + 1ULL) * 3ULL;
    unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(capacity, g_cli_scripts_owner);
    unsigned long long size = 0ULL;
    const int decoded = (bytes != NULL) && EMBED_CALL(cli_base64_text.unbase64, CliBase64TextCfg, .text = data,
                                                      .length = length, .out_bytes = bytes, .capacity = capacity,
                                                      .size_pointer = &size);
    ScriptsProcessesOwn own = {.host = args->lsp, .key = key, .bytes = bytes, .size = size};
    if (decoded)
    {
        cli_serial_run(&s_processes_owner, processes_written_owned, &own);
    }
    const int written = own.done;
    g_platform_guard->persistent_buf_release(bytes, g_cli_scripts_owner);
    if (written)
    {
        mmgr_line_put(args->answer, "null");
        return;
    }
    EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer,
               .text = !decoded ? "the bytes are no base64" : "the program does not take the bytes");
}

// the program of the call's key: its input closed where `kill` is 0, else its whole group ended. null, or the reason
static void processes_handled(const CliScriptsProcessCtx *args, int kill)
{
    unsigned long long key = 0ULL;
    ScriptsProcessesOwn own = {.host = args->lsp, .kill = kill};
    if (processes_key(&(ScriptsProcessesCtx){.json = args->json, .args = args->args}, &key))
    {
        own.key = key;
        cli_serial_run(&s_processes_owner, processes_handled_owned, &own);
    }
    if (!own.done)
    {
        EMBED_CALL(processes_refused, ScriptsProcessesCtx, .answer = args->answer, .text = "no such program runs");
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

void cli_scripts_processes_end(const CliLsp *host)
{
    ScriptsProcessesOwn own = {.host = host};
    cli_serial_run(&s_processes_owner, processes_host_ended_owned, &own);
}
