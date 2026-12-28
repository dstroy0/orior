// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// writer.c: the run's writer (qry_writer.c) from this process. The writer's process starts with the run's .qry and the
// top of the tree. It stops through the run: this process, a member of it, requests it to stop. Every appended or read
// record goes through the run that this process is a member of (qry_member.h). An append is one write into this
// process's ring, and a read is the record where the writer put it. A program's output goes to the run as it comes,
// each piece a record of `<name>.console`, and to this process's own output
#include "base/system_calls/query_internal.h"
#include "file_defs/qry/writer/qry_member.h"
#include "text/messages/messages.h"

typedef struct
{
    const QueryWriter *writer;
    const char *what;
    VerbaLinea *err_msg;
} WriterCtx;

// the environment every program of the run runs with: QRY, QRY_TOP and the PATH, set on this process, which every
// process it starts inherits
EMBED_INLINE void query_writer_environment(const WriterCtx *args)
{
    EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "QRY", .value = args->writer->qry);
    EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "QRY_TOP", .value = args->writer->top);
    EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "PATH", .value = args->writer->path);
}

int query_writer_start(const QueryWriterCtx *args)
{
    unsigned long long *process = args->process_u64s;
    EMBED_CALL(query_writer_environment, WriterCtx, .writer = args->writer);
    const char *const words[4] = {args->writer->binary, args->writer->qry, args->writer->top, EMBED_NULL};
    PlatformProgram started;
    if (!EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &started, .words = words,
                    .folder = EMBED_NULL, .output = QUERY_OUTPUT_NONE))
    {
        command_line_message_put(&(MessageCfg){.id = "writer.run-s-writer-did",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"binary"},
                                               .values = (const char *const[]){args->writer->binary},
                                               .count = 1u});
        return 0;
    }
    *process = started.process;
    return 1;
}

int query_writer_runs(const QueryWriterCtx *args)
{
    return qry_member_writer_runs(args->writer->qry);
}

int query_writer_init(const QueryWriterCtx *args)
{
    for (unsigned int step = 0u; step < QUERY_READY_STEPS; step += 1u)
    {
        if (query_writer_internal.writer_runs(args))
        {
            // the line naming the run's database, printed on the console of whatever started the run, for a reader of
            // the run to find it by
            char line[QUERY_PATH_MAX_LEN + 64u];
            VerbaLinea made = {line, EMBED_SIZEOF(line), 0ULL};
            mmgr_line_put(&made, "  orior_qry_writer: the run of ");
            mmgr_line_put(&made, args->writer->qry);
            mmgr_line_put(&made, " is made\n");
            // the line always fits: its words take 40 bytes, and the .qry is shorter than a path
            if (mmgr_line_ok(&made)) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
            {
                EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = line,
                           .length = made.at);
            }
            return 1;
        }
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 10u);
    }
    return 0;
}

int query_writer_join(const QueryErrMsgWriterCtx *args)
{
    args->writer_out->member = qry_member_joined(args->writer_out->qry) != EMBED_NULL;
    return args->writer_out->member;
}

// 1 where this process is a member of `writer`'s run now
EMBED_INLINE int query_writer_member_now(const WriterCtx *args)
{
    const char *const path = qry_member_path();
    return (path != EMBED_NULL) &&
           (cellul.eq(&(CatenaFinitaCfg){.src = path, .other = args->writer->qry, .cap = POOL_BYTES}));
}

int query_writer_is_member(const QueryCountNameCtx *args)
{
    // a process is a member of one run at a time. A writer that joined its run joins it again where another run took
    // its place since
    return args->writer->member && (EMBED_CALL(query_writer_member_now, WriterCtx, .writer = args->writer) ||
                                    (qry_member_joined(args->writer->qry) != EMBED_NULL));
}

void query_writer_part(const QueryErrMsgWriterCtx *args)
{
    if (args->writer_out->member && EMBED_CALL(query_writer_member_now, WriterCtx, .writer = args->writer_out))
    {
        qry_member_parted();
    }
    args->writer_out->member = 0;
}

int query_writer_stop(const QueryErrMsgWriterCtx *args)
{
    if (EMBED_CALL(query_count_name_internal.writer_is_member, QueryCountNameCtx, .writer = args->writer_out))
    {
        qry_member_stopped();
        return 1;
    }
    if (qry_member_joined(args->writer_out->qry) == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "run.no-writer-runs",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"qry"},
                                               .values = (const char *const[]){args->writer_out->qry},
                                               .count = 1u});
        return 0;
    }
    qry_member_stopped();
    qry_member_parted();
    return 1;
}

// `what: this process is a member of no run` reported where it is none: 1 where it is one
EMBED_INLINE int query_writer_member(const WriterCtx *args)
{
    const QueryWriter *writer = args->writer;
    const int is_member = EMBED_CALL(query_count_name_internal.writer_is_member, QueryCountNameCtx, .writer = writer);
    if (!is_member)
    {
        command_line_message_put(&(MessageCfg){.id = "writer.process-member-no-run",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"what"},
                                               .values = (const char *const[]){args->what},
                                               .count = 1u});
    }
    return is_member;
}

int query_writer_append(const QueryNameBytesCtx *args)
{
    if (!EMBED_CALL(query_writer_member, WriterCtx, .writer = args->writer, .what = args->name,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    if (qry_member_append(args->name, args->bytes, args->size, args->priority) == 0ULL)
    {
        command_line_message_put(&(MessageCfg){.id = "writer.not-appended-run",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
        return 0;
    }
    // taken by the writer before this returns. Thus what the call appends is there for the next read and the next
    // program
    qry_member_settled();
    return 1;
}

int query_writer_file(const QueryPathBytesSizeCtx *args)
{
    if (!EMBED_CALL(query_writer_member, WriterCtx, .writer = args->writer, .what = args->path,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    if (qry_member_filed(args->path, args->bytes, args->size) == 0ULL)
    {
        command_line_message_put(&(MessageCfg){.id = "writer.not-written-through-run",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    qry_member_settled();
    return 1;
}

int query_writer_let_go(const QueryPathBytesSizeCtx *args)
{
    if (!EMBED_CALL(query_writer_member, WriterCtx, .writer = args->writer, .what = args->path,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    if (qry_member_let_go(args->path) == 0ULL)
    {
        command_line_message_put(&(MessageCfg){.id = "writer.not-written-through-run",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    qry_member_settled();
    return 1;
}

// The file at `path` filed to the run as the run leaves it. Where the run holds a record of the file of any kind
// (qry_member_file_held), the run keeps its file, and the call files nothing. Else the call files the file as the tree
// holds it
int query_writer_leave(const QueryPathBytesSizeCtx *args)
{
    if (qry_member_file_held(args->path))
    {
        return 1;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = platform_file_mapped(args->path, &size);
    if (bytes == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "writer.could-not-read",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    const int filed =
        EMBED_CALL(query_path_bytes_size_internal.writer_file, QueryPathBytesSizeCtx, .writer = args->writer,
                   .path = args->path, .bytes = bytes, .size = size, .err_msg = args->err_msg);
    platform_file_unmapped(bytes, size);
    return filed;
}

int query_writer_tee(const QueryWordsNameCtx *args)
{
    long long *code = args->code;
    char console[QRY_NAME_MAX_LEN + 1u];
    VerbaLinea console_line = {console, EMBED_SIZEOF(console), 0ULL};
    mmgr_line_put(&console_line, args->name);
    mmgr_line_put(&console_line, ".console");
    if ((mmgr_line_finish(&console_line) == 0ULL) || !EMBED_CALL(query_writer_member, WriterCtx, .writer = args->writer,
                                                                 .what = args->name, .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(query_writer_environment, WriterCtx, .writer = args->writer);
    PlatformProgram child;
    if (!EMBED_CALL(query_started_internal.process_start, QueryStartedCtx, .started = &child, .words = args->words,
                    .folder = args->context->root, .output = QUERY_OUTPUT_PIPED))
    {
        command_line_message_put(&(MessageCfg){.id = "tessera-service.could-not-started",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"words"},
                                               .values = (const char *const[]){args->words[0]},
                                               .count = 1u});
        return 0;
    }
    static char s_piece[65536];
    for (;;)
    {
        const unsigned long long got =
            EMBED_CALL(query_process_piece_internal.process_read, QueryProcessPieceCtx, .process = &child,
                       .piece = s_piece, .capacity_u64 = EMBED_SIZEOF(s_piece));
        if (got == 0ULL)
        {
            break;
        }
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = s_piece, .length = got);
        qry_member_append(console, s_piece, got, QRY_ORDINARY);
    }
    *code = EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = &child);
    qry_member_settled();
    return 1;
}
