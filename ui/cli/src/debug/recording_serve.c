// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// recording_serve.c: the run that a replay steps through. The shim runs the program and reports its output as it
// comes. When the run ends, the file reads the recording, reports what it holds, and ends the run
#include "../../../../includes/messages/messages.h"
#include "../tests/test_runs.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "recording_internal.h"
#include "../../../../includes/command_line/cli_internal.h"

// the bytes of one line of the run's output reported
#define CLI_RECORDING_OUTPUT_LINE 65536u
// One reader of the output or the errors of the run: the pipe, and the category of its lines in the report. Then the
// line so far, and the event that reports it
typedef struct
{
    unsigned long long pipe;
    const char *category;
    char line[CLI_RECORDING_OUTPUT_LINE];
    char out_buf[(CLI_RECORDING_OUTPUT_LINE * 6u) + 256u];
    CliThread thread;
} CliRecordingReader;

// The run under the recorder: its process, and whether it continues while the adapter has not ended it. Then whether
// its readers continue, and the adapter that they report to. Then its out file, the readers, its words and PATH. Last,
// the count of recorded runs, which gives the name of each out file
static PlatformProgram s_running;
static int s_has_running;
static embed_atomic_u32 s_going;
static embed_atomic_u32 s_readers;
static CliDap *s_dap;
static char s_out[CLI_PATH_MAX_LEN];
static CliRecordingReader s_output;
static CliRecordingReader s_errors;
static CliWords s_words;
static char s_path[CLI_PATH_MAX_LEN * 8u];
static unsigned long long s_recordings;
static CliWake s_wake = CLI_WAKE_INIT;

// the run ended where it goes on; and the same, then waited for until its readers end
void cli_recording_run_kill(void)
{
    if (s_has_running)
    {
        EMBED_CALL(cli_cols_internal.spawn_kill, CliColsCtx, .spawned_read = &s_running);
        s_has_running = 0;
    }
}

void cli_recording_run_end(void)
{
    cli_recording_run_kill();
    unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
    while (EMBED_ATOMIC_LOAD(&s_going) != 0u)
    {
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_wake, .seen = wake_seen);
        wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
    }
}

typedef struct
{
    CliRecordingReader *reader;
    unsigned long long size;
} RecordingServeCtx;
// a line of the run's output or errors sent to the client as an output event, the newline that ends it retained
EMBED_INLINE void serve_line_emit(const RecordingServeCtx *args)
{
    unsigned long long size = args->size;
    VerbaLinea out = {args->reader->out_buf, sizeof(args->reader->out_buf), 0ULL};
    mmgr_line_put(&out, "{\"type\":\"event\",\"event\":\"output\",\"body\":{\"category\":\"");
    mmgr_line_put(&out, args->reader->category);
    mmgr_line_put(&out, "\",\"output\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)args->reader->line, .length = size);
    mmgr_line_put(&out, "}}");
    (void)EMBED_CALL(cli_dap_message.send, CliDapMessageCfg, .dap = s_dap, .message = out.out, .size = out.at);
}

// What the run writes to one pipe read until it ends, a line at a time, a line longer than the capacity sent in pieces.
// 1 where the pipe ended, 0 where the pool refused a pass first. The read blocks onto the reader's own stack with no
// pass of the pool, and the send of each piece's lines takes a pass
EMBED_INLINE int serve_lines(const RecordingServeCtx *args)
{
    char piece[4096];
    unsigned long long used = 0ULL;
    PlatformPoolPass pass;
    for (unsigned long long count =
             EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                        .pipe_handle = args->reader->pipe, .piece = piece, .capacity = sizeof(piece));
         count > 0ULL; count = EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                                          .pipe_handle = args->reader->pipe, .piece = piece, .capacity = sizeof(piece)))
    {
        if (!platform_pool_pass_entered(&pass))
        {
            return 0;
        }
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            args->reader->line[used] = piece[at];
            used += 1ULL;
            if ((piece[at] == '\n') || (used == CLI_RECORDING_OUTPUT_LINE))
            {
                EMBED_CALL(serve_line_emit, RecordingServeCtx, .reader = args->reader, .size = used);
                used = 0ULL;
            }
        }
        platform_pool_pass_left(&pass);
    }
    if (!platform_pool_pass_entered(&pass))
    {
        return 0;
    }
    if (used > 0ULL)
    {
        EMBED_CALL(serve_line_emit, RecordingServeCtx, .reader = args->reader, .size = used);
    }
    platform_pool_pass_left(&pass);
    return 1;
}

// A reader's end. The last reader waits on the run and lets its process go. Then it passes the adapter the recording
// with the code that the run ended with, none where a stop or a signal ended it.
//
// One fetch-sub lowers the count of readers. Thus the reader that takes it to 0 alone is the last. Where the pool
// refused a pass, the process ends. The last reader then ends the run's static state alone, and a wait on the run ends
static void serve_read(void *context)
{
    CliRecordingReader *const reader = (CliRecordingReader *)context;
    const int open = EMBED_CALL(serve_lines, RecordingServeCtx, .reader = reader);
    const int last = (EMBED_CALL(embed_atomic_u32_table.fetch_sub, EmbedAtomicU32FetchSubCfg, .word = &s_readers,
                                 .value = 1u) == 1u);
    if (!last)
    {
        return;
    }
    PlatformPoolPass pass;
    if (!open || !platform_pool_pass_entered(&pass))
    {
        EMBED_ATOMIC_STORE(&s_going, 0u);
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
        return;
    }
    const long long status = EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &s_running);
    const int has_code = s_has_running && (status >= 0LL);
    s_has_running = 0;
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &s_running);
    char recorded[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea out = {recorded, sizeof(recorded), 0ULL};
    mmgr_line_put(&out, "{\"type\":\"orior\",\"event\":\"recorded\",\"out\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &out,
               .text_bytes = (const unsigned char *)s_out,
               .length = cellul.len(&(CatenaFinitaCfg){.src = s_out, .cap = CLI_POOL_BYTES}));
    mmgr_line_put(&out, ",\"code\":");
    if (has_code)
    {
        mmgr_line_decimal_signed(&out, status);
    }
    else
    {
        mmgr_line_put(&out, "null");
    }
    mmgr_line_ch(&out, '}');
    // The call lets the run go before it gives the recording to the adapter. A record that waits on this end, on the
    // thread of the adapter, then does not wait while the adapter takes the message
    CliDap *const dap = s_dap;
    EMBED_ATOMIC_STORE(&s_going, 0u);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
    (void)EMBED_CALL(cli_dap_message.itself, CliDapMessageCfg, .dap = dap, .message = out.out, .size = out.at);
    EMBED_CALL(cli_dap.unref, CliDapCfg, .dap = dap);
    platform_pool_pass_left(&pass);
}

// the program run under the recorder, the shim given it as its input, its output sent as it comes: 1, or 0 with why
// given. The call first ends a run that the replay recorded before
int cli_recording_run(const CliRecordingDapCtx *args)
{
    CliDap *dap = args->dap;
    char python[CLI_PATH_MAX_LEN];
    if (g_cli_replay->python[0] != '\0')
    {
        memor.cpy(&(MemoriaCfg){
            .dst = python,
            .src = g_cli_replay->python,
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = g_cli_replay->python, .cap = CLI_POOL_BYTES}) + 1u});
    }
    else if (!EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        mmgr_line_put(args->err_msg, cli_message("profile.cannot-find-python-set"));
        return 0;
    }
    cli_recording_run_end();
    char temporary[CLI_PATH_MAX_LEN];
    char name[96];
    VerbaLinea name_line = {name, sizeof(name), 0ULL};
    mmgr_line_put(&name_line, "orior-recording-");
    mmgr_line_decimal(&name_line, cli_process_own(), 1u);
    mmgr_line_ch(&name_line, '-');
    mmgr_line_decimal(&name_line, s_recordings, 1u);
    mmgr_line_put(&name_line, ".jsonl");
    mmgr_line_finish(&name_line);
    s_recordings += 1ULL;
    EMBED_CALL(cli_folder_internal.temp_folder, CliFolderCtx, .folder_out = temporary);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = temporary, .relative = name, .joined = s_out);
    EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = s_path, .size = sizeof(s_path));
    const PlatformSetting settings[2] = {{"PATH", s_path}, {"PYTHONUNBUFFERED", "1"}};
    s_words.count = 0u;
    s_words.used = 0u;
    s_words.full = 0;
    const char *const words[5] = {python, "-", s_out, g_cli_replay->root, g_cli_replay->program};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &s_words,
                   .word_text = words[at]);
    }
    memor.set(&(MemoriaCfg){.dst = &s_running, .val = 0, .bytes = sizeof(s_running)});
    if (!EMBED_CALL(cli_words_err_msg_internal.spawn_feed, CliWordsErrMsgCtx, .spawned = &s_running,
                    .words = s_words.word_text, .folder = g_cli_replay->root, .settings = settings, .count = 2u,
                    .detached = 1, .err_msg = args->err_msg))
    {
        mmgr_line_put(args->err_msg, ": ");
        mmgr_line_put(args->err_msg, python);
        return 0;
    }
    const int supplied =
        EMBED_CALL(cli_pipe_handle_internal.spawn_write, CliPipeHandleCtx, .pipe_handle = s_running.in,
                   .bytes = g_cli_recording_shim,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = g_cli_recording_shim, .cap = CLI_POOL_BYTES}));
    EMBED_CALL(cli_spawned_internal.spawn_input_close, CliSpawnedCtx, .spawned = &s_running);
    if (!supplied)
    {
        EMBED_CALL(cli_cols_internal.spawn_kill, CliColsCtx, .spawned_read = &s_running);
        (void)EMBED_CALL(cli_spawned_internal.spawn_wait, CliSpawnedCtx, .spawned = &s_running);
        EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &s_running);
        cli_message_put(&(CliMessageCfg){.id = "recording-serve.cannot-give-shim",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"python"},
                                         .values = (const char *const[]){python},
                                         .count = 1u});
        return 0;
    }
    EMBED_CALL(cli_dap.ref, CliDapCfg, .dap = dap);
    s_dap = dap;
    s_has_running = 1;
    EMBED_ATOMIC_STORE(&s_going, 1u);
    EMBED_ATOMIC_STORE(&s_readers, 2u);
    s_output.pipe = s_running.out;
    s_output.category = "stdout";
    s_output.thread = (CliThread){serve_read, &s_output};
    s_errors.pipe = s_running.err;
    s_errors.category = "stderr";
    s_errors.thread = (CliThread){serve_read, &s_errors};
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_errors.thread))
    {
        serve_read(&s_errors);
    }
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_output.thread))
    {
        serve_read(&s_output);
    }
    return 1;
}

// The call reads the recording from the recorder and sends what it holds. The replay stops at the first breakpoint
// that it reaches, or at the first raise where raises stop it. Otherwise it stops at its first step
void cli_recording_on_record(const CliRecordingDapJsonCtx *args)
{
    CliDap *dap = args->dap;
    unsigned int message = args->message;
    const CliRecording *const recording = &g_cli_replay->recording;
    char out[CLI_PATH_MAX_LEN];
    unsigned long long length = 0ULL;
    const char *const path =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json,
                                      .object = message, .name = "out"),
                   .length_pointer = &length);
    VerbaLinea out_line = {out, sizeof(out), 0ULL};
    mmgr_line_put_n(&out_line, (path != NULL) ? path : "", length);
    mmgr_line_finish(&out_line);
    EMBED_CALL(cli_recording_path_internal.read, CliRecordingPathCtx, .path = out);
    const unsigned int code_node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = args->json, .object = message, .name = "code");
    const char *const written = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                           .json_read = args->json, .node = code_node, .type = CFG_JSON_NUMBER)
                                    ? args->json->text + args->json->node[code_node].text
                                    : NULL;
    const unsigned long long digits = (written != NULL) ? args->json->node[code_node].length : 0ULL;
    const int negative = (digits > 0ULL) && (written[0] == '-');
    int has_code = recording->has_code || ((digits > (negative ? 1ULL : 0ULL)) && (digits <= 19ULL));
    long long code = 0LL;
    for (unsigned long long at = negative ? 1ULL : 0ULL; !recording->has_code && has_code && (at < digits); at += 1ULL)
    {
        // Explicit cast reads the byte as its code point
        has_code = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)written[at]});
        code = (code * 10LL) + (long long)(written[at] - '0');
    }
    if (recording->has_code)
    {
        code = recording->code;
    }
    else if (negative)
    {
        code = -code;
    }
    char line_buf[512];
    VerbaLinea line = {line_buf, sizeof(line_buf), 0ULL};
    char number[32];
    VerbaLinea number_line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal_signed(&number_line, code);
    (void)mmgr_line_finish(&number_line);
    const char *const whole = has_code ? "recording-serve.recorded-exit-code" : "recording-serve.recorded-exit-unknown";
    const char *const said = (recording->step_count == 0u) ? "recording-serve.nothing-recorded"
                             : recording->cut              ? "recording-serve.recorded-first"
                                                           : whole;
    cli_message_put(&(CliMessageCfg){.id = said,
                                     .out = &line,
                                     .names = (const char *const[]){"code"},
                                     .values = (const char *const[]){number},
                                     .count = 1u,
                                     .number_names = (const char *const[]){"count"},
                                     .numbers = (const unsigned long long[]){recording->step_count},
                                     .number_count = 1u});
    mmgr_line_ch(&line, '\n');
    char event_buf[1024];
    VerbaLinea event = {event_buf, sizeof(event_buf), 0ULL};
    mmgr_line_put(&event, "{\"type\":\"event\",\"event\":\"output\",\"body\":{\"category\":\"console\",\"output\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &event,
               .text_bytes = (const unsigned char *)line.out, .length = line.at);
    mmgr_line_put(&event, "}}");
    (void)EMBED_CALL(cli_dap_message.send, CliDapMessageCfg, .dap = dap, .message = event.out, .size = event.at);
    if (recording->step_count == 0u)
    {
        const char terminated[] = "{\"type\":\"event\",\"event\":\"terminated\",\"body\":{}}";
        (void)EMBED_CALL(cli_dap_message.send, CliDapMessageCfg, .dap = dap, .message = terminated,
                         .size = sizeof(terminated) - 1u);
        return;
    }
    unsigned int first = recording->step_count;
    for (unsigned int step = 0u; (step < recording->step_count) && (first == recording->step_count); step += 1u)
    {
        first =
            (EMBED_CALL(cli_recording_serial_step_internal.replay_at_breakpoint, CliRecordingSerialStepCtx,
                        .step = step) ||
             EMBED_CALL(cli_recording_serial_step_internal.replay_at_raise, CliRecordingSerialStepCtx, .step = step))
                ? step
                : first;
    }
    g_cli_replay->at = (first < recording->step_count) ? first : 0u;
    const char *reason;
    if (first == recording->step_count)
    {
        reason = "start";
    }
    else if (EMBED_CALL(cli_recording_serial_step_internal.replay_at_raise, CliRecordingSerialStepCtx, .step = first) &&
             !EMBED_CALL(cli_recording_serial_step_internal.replay_at_breakpoint, CliRecordingSerialStepCtx,
                         .step = first))
    {
        reason = "exception";
    }
    else
    {
        reason = "breakpoint";
    }
    EMBED_CALL(cli_recording_dap_reason_internal.replay_stopped_send, CliRecordingDapReasonCtx, .dap = dap,
               .reason = reason);
}
