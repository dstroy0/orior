// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tessera_service.c: the jobs of the system's tessera daemon as a service (tessera_service.h). The call reads the job's
// word, builds the daemon with the reader's rights, and runs the job with the system's. A process that holds the rights
// runs the job itself. Else orior's own program runs again as `tessera-raised`, and writes its account to a file.
// This process prints that account once the raised one ends
#include "tessera_service.h"
#include "../../develop/executables/executables.h"
#include "../../text/messages/messages.h"

// the jobs, as the reader names them
#define TESSERA_SERVICE_JOB_COUNT 5u
static const char *const s_tessera_service_jobs[TESSERA_SERVICE_JOB_COUNT] = {"install", "start", "stop", "reinstall",
                                                                              "clean"};

// the account of a job that runs raised: the lines so far, and the file that the reader's process reads them from
#define TESSERA_SERVICE_ACCOUNT_BYTES (1u << 16u)
typedef struct
{
    char text[TESSERA_SERVICE_ACCOUNT_BYTES];
    unsigned long long used;
    const char *path;
} TesseraServiceAccountCtx;
static TesseraServiceAccountCtx s_tessera_service_account;

// whether `job` is the job `name`
static int tessera_service_is(const char *job, const char *name)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = job, .other = name, .cap = POOL_BYTES});
}

// whether `job` is one of the jobs
static int tessera_service_known(const char *job)
{
    for (unsigned int at = 0u; at < TESSERA_SERVICE_JOB_COUNT; at += 1u)
    {
        if (tessera_service_is(job, s_tessera_service_jobs[at]))
        {
            return 1;
        }
    }
    return 0;
}

void tessera_service_said(const TesseraServiceCfg *job, const char *text)
{
    job->say(job->context, text);
}

int tessera_service_path(const TesseraServicePathCfg *args)
{
    VerbaLinea line = {args->path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->job->root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, args->part);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        command_line_message_put(&(MessageCfg){.id = "tessera-service.path-orior-s-tree",
                                               .out = args->job->err_msg,
                                               .names = (const char *const[]){"root"},
                                               .values = (const char *const[]){args->job->root},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

// the line in `line`, `length` bytes, said on the job's account under the program that printed it
static void tessera_service_printed(const TesseraServiceCfg *job, char *line, unsigned long long length)
{
    length -= EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = line, .cap = (embed_word)length, .other = "\r");
    line[length] = '\0';
    job->say(job->context, line);
}

long long tessera_service_ran(const TesseraServiceRunCfg *args)
{
    // the words said first, as a shell would read them
    char said[PATH_MAX_LEN];
    VerbaLinea words = {said, EMBED_SIZEOF(said), 0ULL};
    mmgr_line_put(&words, "  $");
    for (unsigned int at = 0u; args->words[at] != EMBED_NULL; at += 1u)
    {
        mmgr_line_ch(&words, ' ');
        mmgr_line_put(&words, args->words[at]);
    }
    if ((args->out == EMBED_NULL) && (mmgr_line_finish(&words) != 0ULL))
    {
        args->job->say(args->job->context, said);
    }
    PlatformProgram child;
    if (!EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &child, .words = args->words,
                    .folder = EMBED_NULL, .output = QUERY_OUTPUT_PIPED))
    {
        command_line_message_put(&(MessageCfg){.id = "tessera-service.could-not-started",
                                               .out = args->job->err_msg,
                                               .names = (const char *const[]){"words"},
                                               .values = (const char *const[]){args->words[0]},
                                               .count = 1u});
        return -1LL;
    }
    // A program's lines, each said as it ends, or its output kept whole. The account hears a line past the room in
    // parts
    char line[1024];
    unsigned long long held = 0ULL;
    unsigned long long written = 0ULL;
    char piece[4096];
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(query_process_piece_internal.process_read, QueryProcessPieceCtx, .process = &child,
                       .piece = piece, .capacity_u64 = EMBED_SIZEOF(piece));
        if (got == 0ULL)
        {
            break;
        }
        if (args->out != EMBED_NULL)
        {
            // the output keeps what fits before its terminator, and drops the rest
            const unsigned long long room = (written < args->capacity) ? (args->capacity - written - 1ULL) : 0ULL;
            const unsigned long long kept = (got < room) ? got : room;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &args->out[written], .src = piece, .bytes = (embed_word)kept);
            written += kept;
            continue;
        }
        for (unsigned long long at = 0ULL; at < got;)
        {
            const char *const newline = (const char *)EMBED_CALL(
                memor.chr, MemoriaCfg, .src = &piece[at], .bytes = (embed_word)(got - at), .val = (embed_u8)'\n');
            // the cast measures a newline that the piece holds at or after `at`
            const unsigned long long end = (newline != EMBED_NULL) ? (unsigned long long)(newline - piece) : got;
            // a full line goes to the account before it takes the next byte
            while (at < end)
            {
                if (held == (EMBED_SIZEOF(line) - 1u))
                {
                    tessera_service_printed(args->job, line, held);
                    held = 0ULL;
                }
                const unsigned long long room = (EMBED_SIZEOF(line) - 1u) - held;
                const unsigned long long taken = ((end - at) < room) ? (end - at) : room;
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &line[held], .src = &piece[at], .bytes = (embed_word)taken);
                held += taken;
                at += taken;
            }
            if (newline != EMBED_NULL)
            {
                tessera_service_printed(args->job, line, held);
                held = 0ULL;
                at = end + 1ULL;
            }
        }
    }
    if (held != 0ULL)
    {
        tessera_service_printed(args->job, line, held);
    }
    if (args->out != EMBED_NULL)
    {
        args->out[written] = '\0';
    }
    return EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = &child);
}

// The daemon built in orior's tree with the reader's own rights, as `harness.py build tessera` builds it. 1, or 0 with
// why
static int tessera_service_built(const TesseraServiceCfg *args)
{
    char bash[PATH_MAX_LEN];
    char script[PATH_MAX_LEN];
    if (!EMBED_CALL(executables_tool.program, ExecutablesToolCfg, .tool = "bash", .name = "bash", .path = bash,
                    .err_msg = args->err_msg) ||
        !EMBED_CALL(tessera_service_path, TesseraServicePathCfg, .job = args,
                    .part = TESSERA_SERVICE_SOURCES "/build.sh", .path = script))
    {
        return 0;
    }
    args->say(args->context, command_line_message("tessera-service.building"));
    const char *const words[3] = {bash, script, EMBED_NULL};
    if (EMBED_CALL(tessera_service_ran, TesseraServiceRunCfg, .job = args, .words = words) != 0LL)
    {
        mmgr_line_put(args->err_msg, command_line_message("tessera-service.daemon-s-build-failed"));
        return 0;
    }
    return 1;
}

// the account of a job that runs raised, said by the reader's process: each line of the file at `path`
static void tessera_service_account_said(const TesseraServiceCfg *args, const char *path)
{
    // Explicit cast reads the account's bytes as its text
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)s_tessera_service_account.text,
                                                         EMBED_SIZEOF(s_tessera_service_account.text) - 1u);
    if (size >= EMBED_SIZEOF(s_tessera_service_account.text))
    {
        return;
    }
    char *const text = s_tessera_service_account.text;
    unsigned long long start = 0ULL;
    const char *end = cellul.chr(&(CatenaFinitaCfg){.src = text, .cap = size, .byte = '\n'});
    while (end != EMBED_NULL)
    {
        // a line end that chr finds lies inside the account
        const unsigned long long at = (unsigned long long)(end - text);
        text[at] = '\0';
        args->say(args->context, text + start);
        start = at + 1ULL;
        end = cellul.chr(&(CatenaFinitaCfg){.src = text + start, .cap = size - start, .byte = '\n'});
    }
}

// The job run with the rights that the system prompts the reader for: orior's own program again, as
// `tessera-raised`. Its account goes to a file in a folder of the reader's own, and this process says it after. 1, or 0
// with why
static int tessera_service_raised_run(const TesseraServiceCfg *args)
{
    char program[PATH_MAX_LEN];
    char base[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    char account[PATH_MAX_LEN];
    EMBED_CALL(folder_internal.temp_folder, FolderCtx, .folder_out = base);
    VerbaLinea folder_line = {folder, EMBED_SIZEOF(folder), 0ULL};
    mmgr_line_put(&folder_line, base);
    mmgr_line_put(&folder_line, "/orior-raised");
    VerbaLinea account_line = {account, EMBED_SIZEOF(account), 0ULL};
    mmgr_line_put(&account_line, (mmgr_line_finish(&folder_line) != 0ULL) ? folder : "");
    mmgr_line_put(&account_line, "/tessera-");
    mmgr_line_decimal(&account_line, process_own(), 0u);
    mmgr_line_put(&account_line, ".txt");
    if ((mmgr_line_finish(&account_line) == 0ULL) ||
        !EMBED_CALL(path_capacity_internal.program_own, PathCapacityCtx, .path_out = program,
                    .capacity_bytes = EMBED_SIZEOF(program)) ||
        !EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder) ||
        !EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = account, .bytes = "",
                    .size = 0ULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("tessera-service.file-raised-job-s"));
        return 0;
    }
    args->say(args->context, command_line_message("tessera-service.elevating"));
    if (!tessera_service_is(args->job, "start") && !tessera_service_is(args->job, "install"))
    {
        args->say(args->context, command_line_message("tessera-service.draining"));
    }
    const char *const words[6] = {program, "tessera-raised", args->job, args->root, account, EMBED_NULL};
    long long code = 1LL;
    const int ran = raised_run(&(RaisedRunCtx){.words = words, .code = &code, .err_msg = args->err_msg});
    if (ran)
    {
        tessera_service_account_said(args, account);
    }
    EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = account);
    if (ran && (code != 0LL))
    {
        command_line_message_put(&(MessageCfg){.id = "tessera-service.tessera-failed",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"job"},
                                               .values = (const char *const[]){args->job},
                                               .count = 1u});
    }
    return ran && (code == 0LL);
}

int tessera_service_asked(const TesseraServiceCfg *args)
{
    char files[PATH_MAX_LEN];
    if (!tessera_service_known(args->job))
    {
        command_line_message_put(&(MessageCfg){.id = "tessera-service.tessera-takes",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"jobs"},
                                               .values = (const char *const[]){TESSERA_SERVICE_JOBS},
                                               .count = 1u});
        return 0;
    }
    if (!EMBED_CALL(tessera_service_path, TesseraServicePathCfg, .job = args, .part = TESSERA_SERVICE_FILES,
                    .path = files))
    {
        return 0;
    }
    if (!EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = files))
    {
        command_line_message_put(&(MessageCfg){.id = "tessera-service.not-orior-s-tree",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"root"},
                                               .values = (const char *const[]){args->root},
                                               .count = 1u});
        return 0;
    }
    // A process that holds the rights builds nothing, since its build would leave files that the reader cannot change.
    // It installs the daemon that the reader built
    const int held = raised_held();
    const int builds = tessera_service_is(args->job, "install") || tessera_service_is(args->job, "reinstall");
    if (builds && !held && !tessera_service_built(args))
    {
        return 0;
    }
    return held ? tessera_service_raised(args) : tessera_service_raised_run(args);
}

// a line of the raised job's account kept, and the account written whole to its file for the reader's process
static void tessera_service_account_line(void *context, const char *text)
{
    (void)context;
    VerbaLinea line = {s_tessera_service_account.text, EMBED_SIZEOF(s_tessera_service_account.text),
                       s_tessera_service_account.used};
    mmgr_line_put(&line, text);
    mmgr_line_ch(&line, '\n');
    if (!mmgr_line_ok(&line))
    {
        return;
    }
    s_tessera_service_account.used = line.at;
    (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                     .path = s_tessera_service_account.path, .bytes = s_tessera_service_account.text,
                     .size = s_tessera_service_account.used);
}

int tessera_service_program(const char *const *words, unsigned int count)
{
    (void)count;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    s_tessera_service_account.path = words[3];
    s_tessera_service_account.used = 0ULL;
    const TesseraServiceCfg job = {.job = words[1],
                                   .root = words[2],
                                   .say = tessera_service_account_line,
                                   .context = EMBED_NULL,
                                   .err_msg = &err_msg};
    const int done = tessera_service_known(words[1]) && tessera_service_raised(&job);
    if (!done)
    {
        if (!tessera_service_known(words[1]))
        {
            command_line_message_put(&(MessageCfg){.id = "tessera-service.tessera-takes",
                                                   .out = &err_msg,
                                                   .names = (const char *const[]){"jobs"},
                                                   .values = (const char *const[]){TESSERA_SERVICE_JOBS},
                                                   .count = 1u});
        }
        if (mmgr_line_finish(&err_msg) == 0ULL)
        {
            err_msg.at = 0ULL;
            command_line_message_put(&(MessageCfg){.id = "tessera-service.tessera-failed",
                                                   .out = &err_msg,
                                                   .names = (const char *const[]){"job"},
                                                   .values = (const char *const[]){words[1]},
                                                   .count = 1u});
            (void)mmgr_line_finish(&err_msg);
        }
        tessera_service_account_line(EMBED_NULL, why);
    }
    return done ? 0 : 1;
}
