// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// jupyter.c: a kernel started with a connection file of orior's, with its sockets connected while it starts and its
// readers on threads of their own. The code references the kernel while it is in use, and lets it go with its last
// reference
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/jupyter/jupyter_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/reply.h"
#include "../../../../includes/text/text.h"

// The jobs of the kernels, on a claim and job ring of their own
static CliJobRing s_kernel_jobs = CLI_JOB_RING_INIT(s_kernel_jobs);

void cli_kernel_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_kernel_jobs, run, context);
}

// how long a kernel has to start and answer that it is ready, and how long each query that it is ready waits, in
// milliseconds
#define CLI_KERNEL_START 60000ULL
#define CLI_KERNEL_READY 2000ULL

const char *cli_jupyter_display_name(const CliJupyterCfg *args)
{
    return EMBED_CALL(cli_jupyter_spec_internal.kernel_text, CliJupyterSpecCtx, .spec = &args->kernel_read->spec,
                      .at = args->kernel_read->spec.display_name);
}

typedef struct
{
    CliKernel *kernel;
    VerbaLinea *err_msg;
    long long code;
    CliSocket *socket;
    unsigned int port;
    const char *type;
    unsigned long long until;
    const char *text;
    const char *name;
    const char *value;
    char *out;
    unsigned long long capacity;
    const char *folder;
    const unsigned int *ports;
    unsigned int *ports_out;
} JupyterCtx;

// the place of the kernel `context` made free, as a job of the kernels
static void jupyter_unplaced_job(void *context)
{
    // Explicit cast reads the context as the kernel whose place goes free
    CliKernel *const kernel = (CliKernel *)context;
    kernel->reserved = 0;
}

// a kernel let go with its last reference: its process ended where it runs, its sockets ended, and its readers waited
// for. Its place goes back once they end. A reader that does not end, as one that reads a pipe that a child of the
// kernel still references, keeps the place
EMBED_INLINE void jupyter_let_go(const JupyterCtx *args)
{
    CliKernel *kernel = args->kernel;
    EMBED_CALL(cli_jupyter_at_internal.kernel_end, CliJupyterAtCtx, .kernel = kernel);
    EMBED_CALL(cli_jupyter_at_internal.kernel_forgotten, CliJupyterAtCtx, .kernel = kernel);
    EMBED_CALL(cli_sock_internal.socket_end, CliSockCtx, .sock = &kernel->shell);
    EMBED_CALL(cli_sock_internal.socket_end, CliSockCtx, .sock = &kernel->control);
    EMBED_CALL(cli_sock_internal.socket_end, CliSockCtx, .sock = &kernel->iopub);
    const unsigned long long until = cli_clock_milliseconds() + CLI_KERNEL_READERS_WAIT;
    // the call reads the wake before the test. Thus a reader that ends between the two ends the wait at once
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &kernel->wake);
        const unsigned long long now = cli_clock_milliseconds();
        if ((EMBED_ATOMIC_LOAD(&kernel->read_state) == 0u) || (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(cli_wake_internal.wake_wait_seen_for, CliWakeCtx, .wake = &kernel->wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    const int ended = (EMBED_ATOMIC_LOAD(&kernel->read_state) == 0u);
    if (!ended)
    {
        return;
    }
    EMBED_CALL(cli_err_msg_internal.socket_close, CliErrMsgCtx, .sock_out = &kernel->shell);
    EMBED_CALL(cli_err_msg_internal.socket_close, CliErrMsgCtx, .sock_out = &kernel->control);
    EMBED_CALL(cli_err_msg_internal.socket_close, CliErrMsgCtx, .sock_out = &kernel->iopub);
    EMBED_CALL(cli_spawned_internal.spawn_close, CliSpawnedCtx, .spawned = &kernel->spawned);
    cli_kernel_run(jupyter_unplaced_job, kernel);
}

static void cli_jupyter_ref_run(const CliJupyterErrMsgKernelFileCfg *args)
{
    args->kernel->refs += 1u;
}

// One call of cli_jupyter_ref as a job of the kernels: its arguments, and its result as the job ends
typedef struct
{
    const CliJupyterErrMsgKernelFileCfg *args;
} CliKernelsJobJupyterRef;

// the job of cli_jupyter_ref, run by the thread that holds the claim of the kernels
static void cli_jupyter_ref_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliKernelsJobJupyterRef *const call = (const CliKernelsJobJupyterRef *)context;
    cli_jupyter_ref_run(call->args);
}

void cli_jupyter_ref(const CliJupyterErrMsgKernelFileCfg *args)
{
    CliKernelsJobJupyterRef call = {args};
    cli_kernel_run(cli_jupyter_ref_job, &call);
}

// One release of a reference: the kernel, and whether it was the last
typedef struct
{
    CliKernel *kernel;
    int last;
} CliKernelUnref;

// a reference of the kernel given back, as a job of the kernels
static void jupyter_unref_job(void *context)
{
    // Explicit cast reads the context as the release of the reference
    CliKernelUnref *const unref = (CliKernelUnref *)context;
    unref->kernel->refs -= 1u;
    unref->last = (unref->kernel->refs == 0u);
}

void cli_jupyter_free(const CliJupyterErrMsgKernelFileCfg *args)
{
    // the last reference lets the kernel go after the job, since the let-go waits on the readers, whose jobs it needs
    CliKernelUnref unref = {args->kernel, 0};
    cli_kernel_run(jupyter_unref_job, &unref);
    if (unref.last)
    {
        EMBED_CALL(jupyter_let_go, JupyterCtx, .kernel = args->kernel);
    }
}

// the bytes of one kernel's wire buffers
#define JUPYTER_KERNEL_BYTES                                                                                           \
    ((unsigned long long)CLI_KERNEL_CONTENT + (3ULL * CLI_KERNEL_REPLY_CAPACITY) + CLI_KERNEL_IOPUB_CAPACITY +         \
     (2ULL * CLI_KERNEL_LINE * 8ULL))

// a free kernel place taken, referenced once and made empty: the kernel, or NULL where every place is in use. The
// places and their wire buffers stay fixed, outside the pool, where they punch no hole in the persistent tier
static CliKernel *jupyter_position_alloc_run(void)
{
    static CliKernel s_kernels[CLI_KERNELS_MAX];
    static char s_kernel_bytes[CLI_KERNELS_MAX][JUPYTER_KERNEL_BYTES];
    static char s_shell_queue[CLI_KERNELS_MAX][CLI_KERNEL_QUEUE_CAPACITY];
    unsigned int place = 0u;
    while ((place < CLI_KERNELS_MAX) && s_kernels[place].reserved)
    {
        place += 1u;
    }
    if (place == CLI_KERNELS_MAX)
    {
        return NULL;
    }
    CliKernel *const kernel = &s_kernels[place];
    kernel->content = s_kernel_bytes[place];
    kernel->debug_reply = kernel->content + CLI_KERNEL_CONTENT;
    kernel->iopub_capacity = (unsigned char *)(kernel->debug_reply + CLI_KERNEL_REPLY_CAPACITY);
    kernel->shell_capacity = kernel->iopub_capacity + CLI_KERNEL_IOPUB_CAPACITY;
    kernel->control_capacity = kernel->shell_capacity + CLI_KERNEL_REPLY_CAPACITY;
    kernel->out_capacity = kernel->control_capacity + CLI_KERNEL_REPLY_CAPACITY;
    kernel->err_capacity = kernel->out_capacity + (CLI_KERNEL_LINE * 8u);
    kernel->reserved = 1;
    kernel->refs = 1u;
    kernel->ended = 0;
    kernel->code = 0LL;
    memor.set(&(MemoriaCfg){.dst = &kernel->spawned, .val = 0, .bytes = sizeof(kernel->spawned)});
    kernel->shell.handle = 0ULL;
    kernel->control.handle = 0ULL;
    kernel->iopub.handle = 0ULL;
    kernel->shell_flight[0] = '\0';
    kernel->shell_queue = mmgr_line_over(s_shell_queue[place], CLI_KERNEL_QUEUE_CAPACITY);
    kernel->shell_queue_from = 0ULL;
    kernel->wake = (CliWake)CLI_WAKE_INIT;
    memor.set(&(MemoriaCfg){.dst = kernel->waiters, .val = 0, .bytes = sizeof(kernel->waiters)});
    EMBED_ATOMIC_STORE(&kernel->read_state, 0u);
    kernel->listening = 0;
    kernel->debug_port = 0u;
    kernel->interrupt_event = 0ULL;
    kernel->connection[0] = '\0';
    return kernel;
}

// One call of jupyter_position_alloc as a job of the kernels: its arguments, and its result as the job ends
typedef struct
{
    CliKernel *result;
} CliKernelsJobJupyterPositionAlloc;

// the job of jupyter_position_alloc, run by the thread that holds the claim of the kernels
static void jupyter_position_alloc_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliKernelsJobJupyterPositionAlloc *const call = (CliKernelsJobJupyterPositionAlloc *)context;
    call->result = jupyter_position_alloc_run();
}

static CliKernel *jupyter_position_alloc(void)
{
    CliKernelsJobJupyterPositionAlloc call = {NULL};
    cli_kernel_run(jupyter_position_alloc_job, &call);
    return call.result;
}

// how a process that ended reports so, as Rust writes an exit status on this system
EMBED_INLINE void jupyter_status_write(const JupyterCtx *args)
{
    EMBED_CALL(cli_jupyter_system.status, CliJupyterSystemCtx, .err_msg = args->err_msg, .code = args->code);
}

// a socket of the kernel's connected, and tried again while the kernel starts and its process exists. The call gives 1,
// or 0 with why reported where the process ended or the time ran out
static int jupyter_connected_while(const JupyterCtx *args)
{
    CliSocket *socket = args->socket;
    unsigned int port = args->port;
    const char *type = args->type;
    VerbaLinea *err_msg = args->err_msg;
    for (;;)
    {
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea refused = {why, sizeof(why), 0ULL};
        if (EMBED_CALL(cli_zmtp_socket_host.connect, CliZmtpSocketHostCfg, .socket_out = socket, .host = "127.0.0.1",
                       .port = port, .type = type, .err_msg = &refused))
        {
            return 1;
        }
        long long code = 0LL;
        // The start hands its kernel to no caller before it returns, and no reader of the kernel writes ended. A
        // connect that sets it returns 0 and ends the chain of connects. Thus ended is 0 here
        if (!args->kernel->ended && // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
            EMBED_CALL(cli_spawned_internal.spawn_poll, CliSpawnedCtx, .spawned = &args->kernel->spawned,
                       .code = &code))
        {
            args->kernel->ended = 1;
            args->kernel->code = code;
        }
        const int ended = args->kernel->ended;
        code = args->kernel->code;
        if (ended)
        {
            char status[CLI_NAME_MAX_LEN];
            VerbaLinea status_line = {status, sizeof(status), 0ULL};
            EMBED_CALL(jupyter_status_write, JupyterCtx, .err_msg = &status_line, .code = code);
            (void)mmgr_line_finish(&status_line);
            cli_message_put(&(CliMessageCfg){.id = "jupyter.kernel-exited-at-start",
                                             .out = err_msg,
                                             .names = (const char *const[]){"status"},
                                             .values = (const char *const[]){status},
                                             .count = 1u});
            return 0;
        }
        if (cli_clock_milliseconds() > args->until)
        {
            cli_message_put(&(CliMessageCfg){.id = "jupyter.kernel-s-socket-did",
                                             .out = err_msg,
                                             .names = (const char *const[]){"type"},
                                             .values = (const char *const[]){type},
                                             .count = 1u});
            mmgr_line_put_n(err_msg, why, refused.at);
            return 0;
        }
        // the pause is the system's wait on the kernel, and its end ends the pause at once
        (void)platform_program_ended_within(&args->kernel->spawned, 100000ULL);
    }
}

// `text` with every `name` in it written as `value` into `out`, sized for `capacity`
EMBED_INLINE void jupyter_replace(const JupyterCtx *args)
{
    const char *text = args->text;
    const char *name = args->name;
    const char *value = args->value;
    char *out = args->out;
    VerbaLinea line = {out, args->capacity, 0ULL};
    EMBED_CALL(cli_text_out_name.append_fill, CliTextOutNameCfg, .out = &line, .text = text, .name = name,
               .value = value);
    mmgr_line_finish(&line);
}

// The program word `text` as the kernel runs it, written into `out`. Where a spec under
// <prefix>/share/jupyter/kernels/<name> names python, as python, python3 or python3.12, it runs the Python of that
// prefix. The Jupyter client does the same. The PATH can hold another python first, as a system alias that a parent
// process cannot start. Any other word, or a prefix with no Python in it, stays as the spec writes it
EMBED_INLINE void jupyter_program(const JupyterCtx *args)
{
    const char *const given = args->text;
    int python = cellul.starts(&(CatenaFinitaCfg){.src = given, .other = "python", .cap = sizeof("python")});
    // every byte after the name a digit or a point
    python = python && (given[6u + cellul.span(&(CatenaFinitaCfg){
                                       .src = &given[6u], .cap = CLI_POOL_BYTES, .other = "0123456789."})] == '\0');
    VerbaLinea line = {args->out, args->capacity, 0ULL};
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = CLI_PATH_MAX_LEN - 1u});
    unsigned long long end = length;
    // the four folders kernels/<name> and share/jupyter above the spec's folder, each cut at its separator
    for (unsigned int up = 0u; python && (up < 4u); up += 1u)
    {
        const unsigned long long past = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg,
                                                   .text = args->folder, .at = end, .set = "/\\");
        python = (past > 0u);
        end = python ? (past - 1u) : 0u;
    }
    char program[CLI_PATH_MAX_LEN];
    if (python)
    {
        char prefix[CLI_PATH_MAX_LEN];
        memor.cpy(&(MemoriaCfg){.dst = prefix, .src = args->folder, .bytes = end});
        prefix[end] = '\0';
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = prefix, .relative = cli_jupyter_system.env_python(),
                   .joined = program);
        python = EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = program);
    }
    mmgr_line_put(&line, python ? program : given);
    mmgr_line_finish(&line);
}

// What one call of jupyter_process_start works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char named[CLI_PATH_TEXT];
    char word[CLI_PATH_TEXT];
    char program[CLI_PATH_TEXT];
} CliJupyterProcessStartCell;

// jupyter_process_start, working in `cell`
EMBED_INLINE int jupyter_process_start_with(const JupyterCtx *args, CliJupyterProcessStartCell *cell)
{
    CliKernel *kernel = args->kernel;
    const char *folder = args->folder;
    VerbaLinea *err_msg = args->err_msg;
    const CliKernelSpec *const spec = &kernel->spec;
    char temporary[CLI_PATH_MAX_LEN];
    char name[96];
    VerbaLinea name_line = {name, sizeof(name), 0ULL};
    mmgr_line_put(&name_line, "orior-kernel-");
    mmgr_line_decimal(&name_line, cli_process_own(), 1u);
    mmgr_line_ch(&name_line, '-');
    mmgr_line_decimal(&name_line, cli_kernel_next(), 1u);
    mmgr_line_put(&name_line, ".json");
    mmgr_line_finish(&name_line);
    EMBED_CALL(cli_folder_internal.temp_folder, CliFolderCtx, .folder_out = temporary);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = temporary, .relative = name, .joined = kernel->connection);
    char info[1024];
    VerbaLinea line = {info, sizeof(info), 0ULL};
    static const char *const keys[5] = {
        "{\"shell_port\":", ",\"iopub_port\":", ",\"stdin_port\":", ",\"control_port\":", ",\"hb_port\":"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        mmgr_line_put(&line, keys[at]);
        mmgr_line_decimal(&line, args->ports[at], 1u);
    }
    mmgr_line_put(&line, ",\"ip\":\"127.0.0.1\",\"key\":\"");
    mmgr_line_put(&line, kernel->key);
    mmgr_line_put(&line, "\",\"transport\":\"tcp\",\"signature_scheme\":\"hmac-sha256\",\"kernel_name\":");
    const char *const kernel_name =
        EMBED_CALL(cli_jupyter_spec_internal.kernel_text, CliJupyterSpecCtx, .spec = spec, .at = spec->name);
    EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &line, .text = kernel_name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = kernel_name, .cap = CLI_POOL_BYTES}));
    mmgr_line_ch(&line, '}');
    if (!mmgr_line_ok(&line) || !EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                            .path = kernel->connection, .bytes = info, .size = line.at))
    {
        cli_message_put(&(CliMessageCfg){.id = "jupyter.cannot-write",
                                         .out = err_msg,
                                         .names = (const char *const[]){"connection"},
                                         .values = (const char *const[]){kernel->connection},
                                         .count = 1u});
        kernel->connection[0] = '\0';
        return 0;
    }
    kernel->words.count = 0u;
    kernel->words.used = 0u;
    kernel->words.full = 0;
    for (unsigned int at = 0u; at < spec->argv_count; at += 1u)
    {
        EMBED_CALL(jupyter_replace, JupyterCtx,
                   .text = EMBED_CALL(cli_jupyter_spec_internal.kernel_text, CliJupyterSpecCtx, .spec = spec,
                                      .at = spec->argv[at]),
                   .name = "{connection_file}", .value = kernel->connection, .out = cell->named,
                   .capacity = sizeof(cell->named));
        EMBED_CALL(jupyter_replace, JupyterCtx, .text = cell->named, .name = "{resource_dir}",
                   .value = EMBED_CALL(cli_jupyter_spec_internal.kernel_text, CliJupyterSpecCtx, .spec = spec,
                                       .at = spec->folder),
                   .out = cell->word, .capacity = sizeof(cell->word));
        if (at == 0u)
        {
            EMBED_CALL(jupyter_program, JupyterCtx, .text = cell->word,
                       .folder = EMBED_CALL(cli_jupyter_spec_internal.kernel_text, CliJupyterSpecCtx, .spec = spec,
                                            .at = spec->folder),
                       .out = cell->program, .capacity = sizeof(cell->program));
        }
        EMBED_CALL(cli_words_words_internal.words_append, CliWordsWordsCtx, .words_words_pointer = &kernel->words,
                   .word_text = (at == 0u) ? cell->program : cell->word);
    }
    if (kernel->words.count == 0u)
    {
        mmgr_line_put(err_msg, cli_message("jupyter.kernel-spec-no-program"));
        return 0;
    }
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < spec->env_count; at += 1u)
    {
        kernel->settings[count] = (PlatformSetting){EMBED_CALL(cli_jupyter_spec_internal.kernel_text, CliJupyterSpecCtx,
                                                               .spec = spec, .at = spec->env_name[at]),
                                                    EMBED_CALL(cli_jupyter_spec_internal.kernel_text, CliJupyterSpecCtx,
                                                               .spec = spec, .at = spec->env_value[at])};
        count += 1u;
    }
    EMBED_CALL(cli_toolchains_count_path.run_path, CliToolchainsCountPathCfg, .path = kernel->path,
               .size = CLI_PATH_TEXT);
    kernel->settings[count] = (PlatformSetting){"PATH", kernel->path};
    count += 1u;
    count = EMBED_CALL(cli_jupyter_system.interrupt_setting, CliJupyterSystemCtx, .kernel = kernel, .count = count);
    if (!EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = &kernel->spawned,
                    .words = kernel->words.word_text, .folder = folder, .settings = kernel->settings, .count = count,
                    .detached = 1, .inherited_handle = kernel->interrupt_event, .err_msg = err_msg))
    {
        return 0;
    }
    kernel->readers[3] = (CliKernelReader){.channel = "log",
                                           .pipe = kernel->spawned.out,
                                           .capacity = kernel->out_capacity,
                                           .capacity_bytes = (CLI_KERNEL_LINE * 8u)};
    kernel->readers[4] = (CliKernelReader){.channel = "log",
                                           .pipe = kernel->spawned.err,
                                           .capacity = kernel->err_capacity,
                                           .capacity_bytes = (CLI_KERNEL_LINE * 8u)};
    EMBED_CALL(cli_jupyter_at_internal.kernel_reader_start, CliJupyterAtCtx, .kernel = kernel, .at = 3u);
    EMBED_CALL(cli_jupyter_at_internal.kernel_reader_start, CliJupyterAtCtx, .kernel = kernel, .at = 4u);
    return 1;
}

// the connection file written, and the kernel's process started with its words, its settings and the PATH that every
// step runs with. Its output and its errors read as the log channel: 1, or 0 with why given
EMBED_INLINE int jupyter_process_start(const JupyterCtx *args)
{
    CliJupyterProcessStartCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_cli_notebook_owner);
    if (cell == NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    const int done = jupyter_process_start_with(args, cell);
    g_platform_guard->buf_release(cell, g_cli_notebook_owner);
    return done;
}

// the ports that the kernel bound, read back from its connection file once the kernel wrote them there. The code looks
// for each every CLI_KERNEL_PORTS_EVERY milliseconds until `until`: 1 with the five into `ports`, or 0 with why given
#define CLI_KERNEL_PORTS_EVERY 20u
EMBED_INLINE int jupyter_ports_read(const JupyterCtx *args)
{
    static const char *const s_keys[5] = {"shell_port", "iopub_port", "stdin_port", "control_port", "hb_port"};
    while (cli_clock_milliseconds() < args->until)
    {
        CliReply file = {NULL, 0ULL};
        unsigned int read = 0u;
        if (EMBED_CALL(cli_reply_path.read, CliReplyPathCfg, .path = args->kernel->connection, .reply_out = &file))
        {
            const unsigned long long root = EMBED_CALL(cli_reply.root, CliReplyCfg, .reply = &file);
            for (unsigned int at = 0u; at < 5u; at += 1u)
            {
                const unsigned long long port =
                    EMBED_CALL(cli_reply_at.whole, CliReplyAtCfg, .reply = &file,
                               .at = EMBED_CALL(cli_reply_object.member, CliReplyObjectCfg, .reply = &file,
                                                .object = root, .key = s_keys[at]));
                // a port is below 65536, which an unsigned int stores
                args->ports_out[at] = ((port > 0ULL) && (port < 65536ULL)) ? (unsigned int)port : 0u;
                read += (args->ports_out[at] > 0u) ? 1u : 0u;
            }
            EMBED_CALL(cli_reply_path.let_go, CliReplyPathCfg, .reply_out = &file);
        }
        if (read == 5u)
        {
            return 1;
        }
        // a process id is below 2^32, which an unsigned int stores
        if (!EMBED_CALL(cli_pid_internal.process_running, CliPidCtx, .pid = (unsigned int)args->kernel->spawned.id))
        {
            mmgr_line_put(args->err_msg, cli_message("jupyter.kernel-ended-before-wrote"));
            return 0;
        }
        // the pause is the system's wait on the kernel, and its end ends the pause at once
        (void)platform_program_ended_within(&args->kernel->spawned, CLI_KERNEL_PORTS_EVERY * 1000ULL);
    }
    mmgr_line_put(args->err_msg, cli_message("jupyter.kernel-wrote-no-ports"));
    return 0;
}

// the kernel's sockets connected, its session made and its sockets' readers started: 1, or 0 with why given
EMBED_INLINE int jupyter_sockets_connect(const JupyterCtx *args)
{
    CliKernel *kernel = args->kernel;
    if (!EMBED_CALL(jupyter_connected_while, JupyterCtx, .kernel = kernel, .socket = &kernel->shell,
                    .port = args->ports[0], .type = "DEALER", .until = args->until, .err_msg = args->err_msg) ||
        !EMBED_CALL(jupyter_connected_while, JupyterCtx, .kernel = kernel, .socket = &kernel->control,
                    .port = args->ports[3], .type = "DEALER", .until = args->until, .err_msg = args->err_msg) ||
        !EMBED_CALL(jupyter_connected_while, JupyterCtx, .kernel = kernel, .socket = &kernel->iopub,
                    .port = args->ports[1], .type = "SUB", .until = args->until, .err_msg = args->err_msg))
    {
        return 0;
    }
    char session[72];
    EMBED_CALL(cli_jupyter_key_internal.kernel_key_init, CliJupyterKeyCtx, .key = session);
    memor.cpy(&(MemoriaCfg){.dst = kernel->session, .src = session, .bytes = 16u});
    kernel->session[16] = '\0';
    kernel->readers[0] = (CliKernelReader){.channel = "iopub",
                                           .socket = &kernel->iopub,
                                           .capacity = kernel->iopub_capacity,
                                           .capacity_bytes = CLI_KERNEL_IOPUB_CAPACITY};
    kernel->readers[1] = (CliKernelReader){.channel = "shell",
                                           .socket = &kernel->shell,
                                           .capacity = kernel->shell_capacity,
                                           .capacity_bytes = CLI_KERNEL_REPLY_CAPACITY,
                                           .replies = 1};
    kernel->readers[2] = (CliKernelReader){.channel = "control",
                                           .socket = &kernel->control,
                                           .capacity = kernel->control_capacity,
                                           .capacity_bytes = CLI_KERNEL_REPLY_CAPACITY,
                                           .replies = 1};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        EMBED_CALL(cli_jupyter_at_internal.kernel_reader_start, CliJupyterAtCtx, .kernel = kernel, .at = at);
    }
    return 1;
}

CliKernel *cli_jupyter_start(const CliJupyterSpecCfg *args)
{
    CliKernelRecvFn recv = args->recv;
    void *context = args->context;
    if (args->spec_read->install != CLI_KERNEL_NONE)
    {
        const char *const kernel = EMBED_CALL(cli_jupyter_spec_internal.kernel_text, CliJupyterSpecCtx,
                                              .spec = args->spec_read, .at = args->spec_read->display_name);
        const char *const install = EMBED_CALL(cli_jupyter_spec_internal.kernel_text, CliJupyterSpecCtx,
                                               .spec = args->spec_read, .at = args->spec_read->install);
        cli_message_put(&(CliMessageCfg){.id = "jupyter.ipykernel-missing",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"kernel", "command"},
                                         .values = (const char *const[]){kernel, install},
                                         .count = 2u});
        return NULL;
    }
    // the kernel binds ports that it chooses itself, each written 0 in its connection file. Then it writes the file
    // again with the ports it bound, which the code reads back from it. Thus the code probes no port and lets none go
    // for another process to take
    unsigned int ports[5] = {0u, 0u, 0u, 0u, 0u};
    CliKernel *const kernel = jupyter_position_alloc();
    if (kernel == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("jupyter.no-more-kernels-run"));
        return NULL;
    }
    memor.cpy(&(MemoriaCfg){.dst = &kernel->spec, .src = args->spec_read, .bytes = sizeof(kernel->spec)});
    kernel->recv = recv;
    kernel->context = context;
    EMBED_CALL(cli_jupyter_key_internal.kernel_key_init, CliJupyterKeyCtx, .key = kernel->key);
    if (!EMBED_CALL(jupyter_process_start, JupyterCtx, .kernel = kernel, .folder = args->folder, .ports = ports,
                    .err_msg = args->err_msg))
    {
        EMBED_CALL(cli_jupyter_at_internal.kernel_forgotten, CliJupyterAtCtx, .kernel = kernel);
        kernel->reserved = 0;
        return NULL;
    }
    const unsigned long long until = cli_clock_milliseconds() + CLI_KERNEL_START;
    // The kernel is ready once it reports what it is; the subscription to what it publishes has had the time to reach
    // it by then
    int ready = EMBED_CALL(jupyter_ports_read, JupyterCtx, .kernel = kernel, .ports_out = ports, .until = until,
                           .err_msg = args->err_msg) &&
                EMBED_CALL(jupyter_sockets_connect, JupyterCtx, .kernel = kernel, .ports = ports, .until = until,
                           .err_msg = args->err_msg);
    int requested = 0;
    while (ready && !requested && (cli_clock_milliseconds() < until))
    {
        char answer[65536];
        VerbaLinea reply = {answer, sizeof(answer), 0ULL};
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea unanswered = {why, sizeof(why), 0ULL};
        requested = EMBED_CALL(cli_jupyter_err_msg.request, CliJupyterErrMsgCfg, .kernel = kernel, .channel = "shell",
                               .msg_type = "kernel_info_request", .content = "{}", .length = 2ULL,
                               .wait = CLI_KERNEL_READY, .reply = &reply, .err_msg = &unanswered);
    }
    if (ready && !requested)
    {
        mmgr_line_put(args->err_msg, cli_message("jupyter.kernel-did-not-answer"));
        ready = 0;
    }
    if (!ready)
    {
        // the code ends a kernel that did not start, and gives its place back once its readers end
        EMBED_CALL(cli_jupyter_err_msg_kernel_file.free, CliJupyterErrMsgKernelFileCfg, .kernel = kernel);
        return NULL;
    }
    return kernel;
}
