// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner_lines.c: a run's output and errors carried line by line as they come, each printed and stored, and the pages a
// job wrote found
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/pool/pool.h"
#include "runner_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

#include "../../../../includes/text/text.h"

// What one stream's carrier reads: its run, its pipe, its stream's name, and whether it ended. Also the line that it
// buffers so far, in a cell of the max that a whole carried line holds, and its size
typedef struct
{
    CliRun *run;
    unsigned long long pipe;
    const char *stream;
    int ended;
    char *pending;
    unsigned long long pending_size;
} CliTransport;
// the max bytes of one whole carried line: the call prints a longer one in pieces of this size
#define CLI_TRANSFERRED_LINE (1u << 18u)

void cli_run_line(const CliRunnerRunStreamCtx *args)
{
    const char *text = args->text;
    const double ms = EMBED_CALL(cli_runner_internal.run_since, CliRunnerCtx, .run_read = args->run);
    EMBED_CALL(cli_runner_lines.lines_append, CliRunnerLinesCfg, .lines = args->run->lines, .text = text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES}));
    if (!args->run->has_first)
    {
        args->run->first = ms;
        args->run->has_first = 1;
    }
    const CliRunEvent event = {
        CLI_RUN_EVENT_LINE, args->run->run, NULL, args->stream, text, 0, 0LL, 0, NULL, 0u, NULL, ms};
    EMBED_CALL(args->run->sink.emit, CliEachEventCfg, .context = args->run->sink.context, .event = &event);
}

typedef struct
{
    const unsigned char *at;
    const unsigned char *end;
    CliTransport *transport;
    const char *bytes;
    unsigned long long length;
    unsigned long long size;
    const char *root;
    const char *path;
    char (*views)[CLI_PATH_MAX_LEN];
    unsigned int *count;
} RunnerLinesCtx;
// the bytes of the UTF-8 sequence at `at` before `end` that is whole and in its shortest form, 0 where none is
EMBED_INLINE unsigned int cli_sequence(const RunnerLinesCtx *args)
{
    const unsigned char lead = args->at[0];
    unsigned int bytes;
    if (lead < 0x80u)
    {
        bytes = 1u;
    }
    else if ((lead >= 0xc2u) && (lead <= 0xdfu))
    {
        bytes = 2u;
    }
    else if ((lead >= 0xe0u) && (lead <= 0xefu))
    {
        bytes = 3u;
    }
    else if ((lead >= 0xf0u) && (lead <= 0xf4u))
    {
        bytes = 4u;
    }
    else
    {
        bytes = 0u;
    }
    if ((bytes == 0u) || ((unsigned long long)(args->end - args->at) < bytes))
    {
        return 0u;
    }
    for (unsigned int step = 1u; step < bytes; step += 1u)
    {
        if ((args->at[step] & 0xc0u) != 0x80u)
        {
            return 0u;
        }
    }
    const unsigned char second = (bytes > 1u) ? args->at[1] : 0x80u;
    const int shortest = !((lead == 0xe0u) && (second < 0xa0u)) && !((lead == 0xedu) && (second >= 0xa0u)) &&
                         !((lead == 0xf0u) && (second < 0x90u)) && !((lead == 0xf4u) && (second >= 0x90u));
    return shortest ? bytes : 0u;
}

// One line of a stream printed, without the `\r` and `\n` at its end. Each byte that starts no character becomes
// U+FFFD. The line goes into a cell of its size, with three bytes for each byte that becomes U+FFFD
EMBED_INLINE void cli_line_emit(const RunnerLinesCtx *args)
{
    unsigned long long length = args->length;
    length = EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = args->bytes, .at = length,
                        .set = "\n\r");
    const unsigned long long capacity = (3ULL * length) + 1ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(capacity, g_cli_runs_owner);
    if (text == NULL)
    {
        return;
    }
    VerbaLinea line = {text, capacity, 0ULL};
    const unsigned char *at = (const unsigned char *)args->bytes;
    const unsigned char *const end = at + length;
    while (at < end)
    {
        const unsigned int size = EMBED_CALL(cli_sequence, RunnerLinesCtx, .at = at, .end = end);
        if (size == 0u)
        {
            mmgr_line_put(&line, "\xef\xbf\xbd");
            at += 1;
            continue;
        }
        mmgr_line_put_n(&line, (const char *)at, size);
        at += size;
    }
    mmgr_line_finish(&line);
    EMBED_CALL(cli_runner_run_stream_internal.run_line, CliRunnerRunStreamCtx, .run = args->transport->run,
               .stream = args->transport->stream, .text = text);
    g_platform_guard->buf_release(text, g_cli_runs_owner);
}

// the buffered line, with `size` bytes of `bytes` after it, printed. Where the call buffers no line or holds no buffer,
// it prints from the bytes. Else it prints from the buffer, which holds both, with a line that ends at the latest at
// the max that it holds
EMBED_INLINE void cli_pending_emit(const RunnerLinesCtx *args)
{
    const char *bytes = args->bytes;
    // the line buffers bytes only in a buffer it holds. Thus a size that is not 0 has a buffer
    if ((args->transport->pending_size == 0ULL) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        (args->transport->pending == NULL))
    {
        EMBED_CALL(cli_line_emit, RunnerLinesCtx, .transport = args->transport, .bytes = bytes, .length = args->size);
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->transport->pending + args->transport->pending_size,
                            .src = bytes,
                            .bytes = (embed_word)args->size});
    EMBED_CALL(cli_line_emit, RunnerLinesCtx, .transport = args->transport, .bytes = args->transport->pending,
               .length = args->transport->pending_size + args->size);
    args->transport->pending_size = 0ULL;
}

static CliWake s_transferred_wake = CLI_WAKE_INIT;

// a stream read to its end, with each line printed as it is whole. The call prints a line of CLI_TRANSFERRED_LINE bytes
// where it reached that many with no end
EMBED_INLINE void cli_stream_lines_print(const RunnerLinesCtx *args)
{
    char piece[4096];
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(cli_capacity_pipe_handle_internal.spawn_read, CliCapacityPipeHandleCtx,
                       .pipe_handle = args->transport->pipe, .piece = piece, .capacity = sizeof(piece));
        if (got == 0ULL)
        {
            break;
        }
        unsigned long long from = 0ULL;
        for (unsigned long long at = 0ULL; at < got; at += 1ULL)
        {
            const unsigned long long pending_size = args->transport->pending_size + (at + 1ULL - from);
            if ((piece[at] == '\n') || (pending_size == CLI_TRANSFERRED_LINE))
            {
                EMBED_CALL(cli_pending_emit, RunnerLinesCtx, .transport = args->transport, .bytes = piece + from,
                           .size = at + 1ULL - from);
                from = at + 1ULL;
            }
        }
        if ((got > from) && (args->transport->pending != NULL))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->transport->pending + args->transport->pending_size,
                                    .src = piece + from,
                                    .bytes = (embed_word)(got - from)});
            args->transport->pending_size += got - from;
        }
        else if (got > from)
        {
            // the call prints as it comes a stream whose cell the pool could not meet
            EMBED_CALL(cli_line_emit, RunnerLinesCtx, .transport = args->transport, .bytes = piece + from,
                       .length = got - from);
        }
    }
    // the line buffers bytes only in a buffer it holds. Thus a size that is not 0 has a buffer
    if ((args->transport->pending_size != 0ULL) && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
        (args->transport->pending != NULL))
    {
        EMBED_CALL(cli_pending_emit, RunnerLinesCtx, .transport = args->transport, .bytes = "", .size = 0ULL);
    }
}

// the ring of the jobs that read and write the end of the carrier of each error stream
static CliJobRing s_transferred_jobs = CLI_JOB_RING_INIT(s_transferred_jobs);

// One look at the end of a carrier as a job of the ring: the carrier, and its end as the job ends
typedef struct
{
    CliTransport *transport;
    int ended;
} CliTransportJobEnded;

// the job that marks the carrier ended
static void cli_transport_ended_set_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    CliTransportJobEnded *const look = (CliTransportJobEnded *)context;
    look->transport->ended = 1;
}

// the job that reads whether the carrier ended
static void cli_transport_ended_read_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    CliTransportJobEnded *const look = (CliTransportJobEnded *)context;
    look->ended = look->transport->ended;
}

static void cli_errors_stream_thread(void *context)
{
    CliTransport *const transport = (CliTransport *)context;
    EMBED_CALL(cli_stream_lines_print, RunnerLinesCtx, .transport = transport);
    CliTransportJobEnded look = {transport, 1};
    cli_job_ring_run(&s_transferred_jobs, cli_transport_ended_set_job, &look);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_transferred_wake);
}

void cli_run_output_relay(const CliRunnerRunSpawnedCtx *args)
{
    // the step's two carriers, retained as long as the step goes, each with a cell of the max a line holds
    CliTransport out_transport = {args->run, args->spawned->out, "stdout", 0, NULL, 0ULL};
    CliTransport err_transport = {args->run, args->spawned->err, "stderr", 0, NULL, 0ULL};
    out_transport.pending = g_platform_guard->temporary_buf_alloc(CLI_TRANSFERRED_LINE, g_cli_runs_owner);
    err_transport.pending = g_platform_guard->temporary_buf_alloc(CLI_TRANSFERRED_LINE, g_cli_runs_owner);
    CliTransport *const out = &out_transport;
    CliTransport *const err = &err_transport;
    CliThread errors = {cli_errors_stream_thread, err};
    const int threaded = EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &errors);
    if (!threaded)
    {
        EMBED_CALL(cli_stream_lines_print, RunnerLinesCtx, .transport = err);
    }
    EMBED_CALL(cli_stream_lines_print, RunnerLinesCtx, .transport = out);
    // the call reads the wake before the test. Thus an end that comes between the two ends the wait at once
    CliTransportJobEnded look = {err, 0};
    while (threaded)
    {
        const unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_transferred_wake);
        cli_job_ring_run(&s_transferred_jobs, cli_transport_ended_read_job, &look);
        if (look.ended)
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_transferred_wake, .seen = wake_seen);
    }
    g_platform_guard->buf_release(out_transport.pending, g_cli_runs_owner);
    g_platform_guard->buf_release(err_transport.pending, g_cli_runs_owner);
}

// a path put among the pages where it is in the tree, by its path there, once
static void cli_page_append(const RunnerLinesCtx *args)
{
    const char *root = args->root;
    const char *path = args->path;
    unsigned int *count = args->count;
    char full[CLI_PATH_MAX_LEN];
    char relative[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = path, .full = full,
                    .capacity = sizeof(full)) ||
        !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = full))
    {
        return;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_POOL_BYTES});
    // A path in the tree goes on past the tree's folder with a byte the system reads between a path's parts. A
    // backslash is one on Windows alone: elsewhere it is a byte of a name, as of a file beside the tree. A full path no
    // longer than the tree's folder is that folder, which is no file
    if (!EMBED_CALL(cli_text_size_one.same, CliTextSizeOneCfg, .one = full, .other_pointer = root, .size = length) ||
        ((full[length] != '\0') && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
         (cellul.chr(&(CatenaFinitaCfg){
              .src = g_cli_system_facts.path_separators, .cap = CLI_POOL_BYTES, .byte = full[length]}) == NULL)))
    {
        return;
    }
    EMBED_CALL(cli_path_root_internal.relative, CliPathRootCtx, .root = root, .path = full, .relative_out = relative);
    unsigned int place = *count;
    for (unsigned int at = 0u; at < *count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->views[at], .other = relative, .cap = CLI_POOL_BYTES}))
        {
            return;
        }
    }
    if (*count >= CLI_VIEWS_MAX)
    {
        return;
    }
    while ((place > 0u) && (EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = args->views[place - 1u],
                                       .other_pointer = relative) > 0))
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->views[place],
            .src = args->views[place - 1u],
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->views[place - 1u], .cap = CLI_POOL_BYTES}) + 1u});
        place -= 1u;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->views[place],
                            .src = relative,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = relative, .cap = CLI_POOL_BYTES}) + 1u});
    *count += 1u;
}

// The .html files of the view folder found
typedef struct
{
    const char *root;
    const char *folder;
    char (*views)[CLI_PATH_MAX_LEN];
    unsigned int *count;
} CliPageWalk;

static void cli_page_each(const CliEachNameIsFolderCfg *args)
{
    const CliPageWalk *const walk = (const CliPageWalk *)args->context;
    const char *const dot = EMBED_CALL(
        cli_text_byte.last, CliTextByteCfg, .text = args->name,
        .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_POOL_BYTES}), .byte = '.');
    if (!args->is_folder && (dot != NULL) &&
        (cellul.eq(&(CatenaFinitaCfg){.src = dot, .other = ".html", .cap = CLI_POOL_BYTES})))
    {
        char path[CLI_PATH_MAX_LEN];
        VerbaLinea line = {path, sizeof(path), 0ULL};
        mmgr_line_put(&line, walk->folder);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, args->name);
        if (mmgr_line_finish(&line) != 0ULL)
        {
            EMBED_CALL(cli_page_append, RunnerLinesCtx, .root = walk->root, .path = path, .views = walk->views,
                       .count = walk->count);
        }
    }
}

unsigned int cli_run_pages(const CliRunnerRootCtx *args)
{
    const char *root = args->root;
    const CliRunLines *lines = args->lines;
    char (*views)[CLI_PATH_MAX_LEN] = args->views;
    unsigned int count = 0u;
    CliPageWalk walk = {root, args->view_out, views, &count};
    EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->view_out,
               .each = cli_page_each, .context_bytess = &walk);
    const unsigned int lines_count =
        EMBED_CALL(cli_runner_lines_index.lines_count, CliRunnerLinesIndexCfg, .lines_read = lines);
    const unsigned long long longest =
        EMBED_CALL(cli_runner_lines_index.lines_longest, CliRunnerLinesIndexCfg, .lines_read = lines);
    // each line read out of the run's rings into one temporary cell sized for the longest
    char *const read =
        (lines_count != 0u) ? g_platform_guard->temporary_buf_alloc(longest + 1ULL, g_cli_runs_owner) : NULL;
    for (unsigned int index = 0u; (read != NULL) && (index < lines_count); index += 1u)
    {
        (void)EMBED_CALL(cli_runner_lines_index.lines_read, CliRunnerLinesIndexCfg, .lines_read = lines, .index = index,
                         .out = read, .capacity = longest + 1ULL);
        const char *at = read;
        while (at[0] != '\0')
        {
            at += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = at, .at = 0ULL,
                             .size = cellul.len(&(CatenaFinitaCfg){.src = at, .cap = CLI_POOL_BYTES}),
                             .set = CLI_TEXT_WHITE);
            const char *end = at;
            end += EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = end, .at = 0ULL,
                              .size = cellul.len(&(CatenaFinitaCfg){.src = end, .cap = CLI_POOL_BYTES}),
                              .set = CLI_TEXT_WHITE);
            // the word trimmed of the quotes, commas and colons about it
            const char *from = at;
            const char *to = end;
            while ((from < to) &&
                   (cellul.chr(&(CatenaFinitaCfg){.src = "\"',:", .cap = CLI_POOL_BYTES, .byte = from[0]}) != NULL))
            {
                from += 1;
            }
            while ((to > from) &&
                   (cellul.chr(&(CatenaFinitaCfg){.src = "\"',:", .cap = CLI_POOL_BYTES, .byte = to[-1]}) != NULL))
            {
                to -= 1;
            }
            at = end;
            if (((to - from) < 5) || (memor.cmp(&(MemoriaCfg){.src = to - 5, .other = ".html", .bytes = 5u}) != 0))
            {
                continue;
            }
            char word_text[CLI_PATH_MAX_LEN];
            char path[CLI_PATH_MAX_LEN];
            VerbaLinea line = {word_text, sizeof(word_text), 0ULL};
            mmgr_line_put_n(&line, from, (unsigned long long)(to - from));
            if (mmgr_line_finish(&line) == 0ULL)
            {
                continue;
            }
            const int whole = EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = word_text) != 0ULL;
            if (whole)
            {
                memor.cpy(&(MemoriaCfg){
                    .dst = path,
                    .src = word_text,
                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = word_text, .cap = CLI_POOL_BYTES}) + 1u});
            }
            else
            {
                EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = word_text, .joined = path);
            }
            EMBED_CALL(cli_page_append, RunnerLinesCtx, .root = root, .path = path, .views = views, .count = &count);
        }
    }
    g_platform_guard->buf_release(read, g_cli_runs_owner);
    return count;
}
