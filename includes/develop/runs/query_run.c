// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// query_run.c: a query run (qry_member.h): its folder, its .qry, its writer's process, whether it joined, and the files
// it read and may leave. Every process that a loop starts reaches the run by QRY. A run's .qry contains everything the
// run did and every file it ran against. It holds each file as the run read it, and as the run left each one that it
// changed. As a run ends, its folder keeps only the newest QRY_RETAINED runs, 64 where QRY_RETAINED names none.
#include "../../base/system_calls/query_internal.h"
#include "../../text/messages/messages.h"
#include "../../text/text.h"

// A run carried from: its path and when it last changed
typedef struct
{
    const char *path;
    unsigned long long changed;
} QueryTransferredRun;
// the folder that holds the course's runs (course.c)
#define QUERY_COURSE_FOLDER "build/engine/course/qry"

typedef struct
{
    const char *path;
    const char *root;
    char *folder;
    QueryRun *run;
    const char *qry;
    const QueryPrograms *programs;
    VerbaLinea *err_msg;
    const QueryRuns *folder_runs_pointer;
    const QueryRuns *course;
    QueryTransferredRun **carried;
} RunCtx;
// the folder `path` is in written into `folder`, the top of the tree where it names none
EMBED_INLINE void query_parent_get(const RunCtx *args)
{
    const char *slash = EMBED_NULL;
    const unsigned long long slash_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .set = "/\\");
    slash = (slash_end != 0ULL) ? (args->path + (slash_end - 1ULL)) : slash;
    VerbaLinea line = {args->folder, QUERY_PATH_MAX_LEN, 0ULL};
    if (slash != EMBED_NULL)
    {
        mmgr_line_put_n(&line, args->path, (unsigned long long)(slash - args->path));
    }
    else
    {
        mmgr_line_put(&line, args->root);
    }
    mmgr_line_finish(&line);
}

// the cells of the files a run reads and may leave taken at their max
EMBED_INLINE void query_run_paths_alloc(const RunCtx *args)
{
    (void)EMBED_CALL(query_paths_internal.paths_alloc, QueryPathsCtx, .paths = &args->run->read,
                     .count = QUERY_LEAVES_MAX);
    (void)EMBED_CALL(query_paths_internal.paths_alloc, QueryPathsCtx, .paths = &args->run->left,
                     .count = QUERY_LEAVES_MAX);
}

// the run's writer named: its program built where stale, its .qry and the top of the tree
EMBED_INLINE int query_run_writer(const RunCtx *args)
{
    const char *root = args->root;
    const QueryPrograms *programs = args->programs;
    VerbaLinea *err_msg = args->err_msg;
    memor.set(&(MemoriaCfg){.dst = args->run, .val = 0, .bytes = EMBED_SIZEOF(*args->run)});
    if (!EMBED_CALL(query_name_capacity_internal.tool_build, QueryNameCapacityCtx, .root = root, .programs = programs,
                    .name = "orior_qry_writer", .binary = args->run->writer.binary,
                    .capacity = EMBED_SIZEOF(args->run->writer.binary), .err_msg = err_msg))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->run->writer.qry,
                            .src = args->qry,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->qry, .cap = POOL_BYTES}) + 1u});
    memor.cpy(&(MemoriaCfg){.dst = args->run->writer.top,
                            .src = root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = POOL_BYTES}) + 1u});
    args->run->writer.path = programs->run_path(programs->context);
    return 1;
}

int query_run_joining(const QueryErrMsgRootCtx *args)
{
    g_platform_guard->buf_release(args->run->read.path, g_query_owner);
    args->run->read = (QueryPaths){EMBED_NULL, 0u, 0u};
    g_platform_guard->buf_release(args->run->left.path, g_query_owner);
    args->run->left = (QueryPaths){EMBED_NULL, 0u, 0u};
    if (!EMBED_CALL(query_run_writer, RunCtx, .run = args->run, .root = args->root, .qry = args->qry,
                    .programs = args->programs, .err_msg = args->err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(query_writer_internal.writer_runs, QueryWriterCtx, .writer = &args->run->writer) ||
        !EMBED_CALL(query_err_msg_writer_internal.writer_join, QueryErrMsgWriterCtx, .writer_out = &args->run->writer))
    {
        command_line_message_put(&(MessageCfg){.id = "run.no-writer-runs",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"qry"},
                                               .values = (const char *const[]){args->qry},
                                               .count = 1u});
        return 0;
    }
    EMBED_CALL(query_parent_get, RunCtx, .path = args->qry, .root = args->root, .folder = args->run->folder);
    args->run->joined = 1;
    EMBED_CALL(query_run_paths_alloc, RunCtx, .run = args->run);
    return 1;
}

int query_run_start(const QueryFolderContextCtx *args)
{
    QueryRun *run = args->run;
    g_platform_guard->buf_release(run->read.path, g_query_owner);
    run->read = (QueryPaths){EMBED_NULL, 0u, 0u};
    g_platform_guard->buf_release(run->left.path, g_query_owner);
    run->left = (QueryPaths){EMBED_NULL, 0u, 0u};
    char qry_path[QUERY_PATH_MAX_LEN];
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "QRY", .value_out = qry_path,
                   .capacity = EMBED_SIZEOF(qry_path)))
    {
        QueryRun joined;
        if (EMBED_CALL(query_run_writer, RunCtx, .run = &joined, .root = args->root, .qry = qry_path,
                       .programs = args->programs, .err_msg = args->err_msg) &&
            EMBED_CALL(query_writer_internal.writer_runs, QueryWriterCtx, .writer = &joined.writer) &&
            EMBED_CALL(query_err_msg_writer_internal.writer_join, QueryErrMsgWriterCtx, .writer_out = &joined.writer))
        {
            *run = joined;
            EMBED_CALL(query_parent_get, RunCtx, .path = qry_path, .root = args->root, .folder = run->folder);
            run->joined = 1;
            EMBED_CALL(query_run_paths_alloc, RunCtx, .run = run);
            return 1;
        }
        args->err_msg->at = 0ULL;
    }
    if (!query_folder_context_internal.folder_init(args))
    {
        command_line_message_put(&(MessageCfg){.id = "run.no-folder",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"folder"},
                                               .values = (const char *const[]){args->folder},
                                               .count = 1u});
        return 0;
    }
    char name[128];
    EMBED_CALL(query_folder_capacity_internal.next_name, QueryFolderCapacityCtx, .folder = args->folder,
               .name_out = name, .capacity = EMBED_SIZEOF(name));
    char qry[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {qry, EMBED_SIZEOF(qry), 0ULL};
    mmgr_line_put(&line, args->folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    char full[QUERY_PATH_MAX_LEN];
    if ((mmgr_line_finish(&line) == 0ULL) ||
        !EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = qry, .full = full,
                    .capacity = EMBED_SIZEOF(full)) ||
        !EMBED_CALL(query_run_writer, RunCtx, .run = run, .root = args->root, .qry = full, .programs = args->programs,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = run->folder,
                            .src = args->folder,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->folder, .cap = POOL_BYTES}) + 1u});
    if (!EMBED_CALL(query_writer_internal.writer_start, QueryWriterCtx, .writer = &run->writer,
                    .process_u64s = &run->process, .err_msg = args->err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(query_writer_internal.writer_init, QueryWriterCtx, .writer = &run->writer))
    {
        mmgr_line_put(args->err_msg, command_line_message("run.run-s-writer-did"));
        return 0;
    }
    if (!EMBED_CALL(query_err_msg_writer_internal.writer_join, QueryErrMsgWriterCtx, .writer_out = &run->writer))
    {
        EMBED_CALL(query_err_msg_writer_internal.writer_stop, QueryErrMsgWriterCtx, .writer_out = &run->writer,
                   .err_msg = args->err_msg);
        mmgr_line_put(args->err_msg, command_line_message("run.run-s-buffer-could"));
        return 0;
    }
    EMBED_CALL(query_run_paths_alloc, RunCtx, .run = run);
    return 1;
}

// the base name of `path`
EMBED_INLINE const char *query_base(const RunCtx *args)
{
    const char *base = args->path;
    const unsigned long long base_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .set = "/\\");
    base = (base_end != 0ULL) ? (args->path + base_end) : base;
    return base;
}

// the runs of `folder`'s and of `course`, where the caller gives `course`, put among those that the run carries from.
// They are newest first by when each last changed, in a cell with one place for each. The call returns their count, and
// the cell into `carried`. EMBED_NULL where there are none, or the call could not take the cell
EMBED_INLINE unsigned int query_transferred_runs(const RunCtx *args)
{
    QueryTransferredRun **carried = args->carried;
    const unsigned int count = args->folder_runs_pointer->count + args->course->count;
    *carried = (count > 0u) ? g_platform_guard->persistent_buf_alloc(
                                  (unsigned long long)count * EMBED_SIZEOF(QueryTransferredRun), g_query_owner)
                            : EMBED_NULL;
    if (*carried == EMBED_NULL)
    {
        return 0u;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const path = (at < args->folder_runs_pointer->count)
                                     ? args->folder_runs_pointer->path[at]
                                     : args->course->path[at - args->folder_runs_pointer->count];
        (*carried)[at] = (QueryTransferredRun){path, 0ULL};
        EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = path,
                   .seconds = &(*carried)[at].changed);
    }
    // newest first: a pass run alone after a course carries what the course left
    for (unsigned int at = 1u; at < count; at += 1u)
    {
        for (unsigned int back = at; (back > 0u) && ((*carried)[back - 1u].changed < (*carried)[back].changed);
             back -= 1u)
        {
            const QueryTransferredRun swap = (*carried)[back];
            (*carried)[back] = (*carried)[back - 1u];
            (*carried)[back - 1u] = swap;
        }
    }
    return count;
}

int query_run_files_add(const QueryCountFolderCtx *args)
{
    char course[QUERY_PATH_MAX_LEN];
    VerbaLinea course_line = {course, EMBED_SIZEOF(course), 0ULL};
    mmgr_line_put(&course_line, args->run->writer.top);
    mmgr_line_ch(&course_line, '/');
    mmgr_line_put(&course_line, QUERY_COURSE_FOLDER);
    mmgr_line_finish(&course_line);
    char full_folder[QUERY_PATH_MAX_LEN];
    char full_course[QUERY_PATH_MAX_LEN];
    const int course_apart =
        !EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = args->folder,
                    .full = full_folder, .capacity = EMBED_SIZEOF(full_folder)) ||
        !EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = course, .full = full_course,
                    .capacity = EMBED_SIZEOF(full_course)) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = full_folder, .other = full_course, .cap = POOL_BYTES}));
    QueryRuns folder_runs;
    QueryRuns course_runs = {EMBED_NULL, EMBED_NULL, 0u};
    (void)EMBED_CALL(query_folder_runs_internal.runs_alloc, QueryFolderRunsCtx, .folder = args->folder,
                     .runs = &folder_runs);
    if (course_apart)
    {
        (void)EMBED_CALL(query_folder_runs_internal.runs_alloc, QueryFolderRunsCtx, .folder = course,
                         .runs = &course_runs);
    }
    QueryTransferredRun *transferred_from = EMBED_NULL;
    const unsigned int runs = EMBED_CALL(query_transferred_runs, RunCtx, .folder_runs_pointer = &folder_runs,
                                         .course = &course_runs, .carried = &transferred_from);
    static const char *s_missing[QUERY_LEAVES_MAX];
    for (unsigned int at = 0u; at < runs; at += 1u)
    {
        unsigned int missing = 0u;
        for (unsigned int file = 0u; (file < args->count) && (missing < QUERY_LEAVES_MAX); file += 1u)
        {
            const unsigned char *bytes = EMBED_NULL;
            unsigned long long size = 0ULL;
            if (!EMBED_CALL(query_count_name_internal.writer_latest, QueryCountNameCtx, .writer = &args->run->writer,
                            .name = EMBED_CALL(query_base, RunCtx, .path = args->files[file]), .bytes_u8s = &bytes,
                            .size_pointer = &size))
            {
                s_missing[missing] = EMBED_CALL(query_base, RunCtx, .path = args->files[file]);
                missing += 1u;
            }
        }
        if (missing == 0u)
        {
            break;
        }
        char named[QUERY_PATH_MAX_LEN];
        char full_named[QUERY_PATH_MAX_LEN];
        char full_qry[QUERY_PATH_MAX_LEN];
        if (!EMBED_CALL(query_capacity_qry_path_internal.open, QueryCapacityQryPathCtx,
                        .qry_path = transferred_from[at].path, .crystal = args->crystal, .named = named,
                        .capacity = EMBED_SIZEOF(named)) ||
            (EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = named, .full = full_named,
                        .capacity = EMBED_SIZEOF(full_named)) &&
             EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = args->run->writer.qry,
                        .full = full_qry, .capacity = EMBED_SIZEOF(full_qry)) &&
             (cellul.eq(&(CatenaFinitaCfg){.src = full_named, .other = full_qry, .cap = POOL_BYTES}))))
        {
            continue;
        }
        char carried[QUERY_LINE_MAX_LEN];
        VerbaLinea transferred_line = {carried, EMBED_SIZEOF(carried), 0ULL};
        EMBED_CALL(query_count_name_internal.writer_records_import, QueryCountNameCtx, .writer = &args->run->writer,
                   .from = named, .names = s_missing, .count = missing, .err_msg = &transferred_line);
    }
    g_platform_guard->buf_release(transferred_from, g_query_owner);
    g_platform_guard->buf_release(course_runs.number, g_query_owner);
    g_platform_guard->buf_release(course_runs.path, g_query_owner);
    course_runs = (QueryRuns){EMBED_NULL, EMBED_NULL, 0u};
    g_platform_guard->buf_release(folder_runs.number, g_query_owner);
    g_platform_guard->buf_release(folder_runs.path, g_query_owner);
    folder_runs = (QueryRuns){EMBED_NULL, EMBED_NULL, 0u};
    for (unsigned int file = 0u; file < args->count; file += 1u)
    {
        const unsigned char *bytes = EMBED_NULL;
        unsigned long long size = 0ULL;
        if (EMBED_CALL(query_count_name_internal.writer_latest, QueryCountNameCtx, .writer = &args->run->writer,
                       .name = EMBED_CALL(query_base, RunCtx, .path = args->files[file]), .bytes_u8s = &bytes,
                       .size_pointer = &size) ||
            !EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->files[file]))
        {
            continue;
        }
        const unsigned char *const mapped = platform_file_mapped(args->files[file], &size);
        if (mapped == EMBED_NULL)
        {
            command_line_message_put(&(MessageCfg){.id = "run.could-not-read",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"files"},
                                                   .values = (const char *const[]){args->files[file]},
                                                   .count = 1u});
            return 0;
        }
        const int appended =
            EMBED_CALL(query_name_bytes_internal.writer_append, QueryNameBytesCtx, .writer = &args->run->writer,
                       .name = EMBED_CALL(query_base, RunCtx, .path = args->files[file]), .bytes = mapped, .size = size,
                       .priority = QRY_ORDINARY, .err_msg = args->err_msg);
        platform_file_unmapped(mapped, size);
        if (!appended)
        {
            return 0;
        }
    }
    return 1;
}

// each of the `count` files of `paths_characters` that is there, put in the run and named among what it read. 1, or 0
// with why given, where the call cannot read a file or its path passes the room that the run names it in
int query_run_read(const QueryCountErrMsgCtx *args)
{
    unsigned int count = args->count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (!EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->paths_characters[at]))
        {
            continue;
        }
        // a caller passes a path from the command line, and the run's record names each file in a room of a path
        if (cellul.len(&(CatenaFinitaCfg){.src = args->paths_characters[at], .cap = QUERY_PATH_MAX_LEN}) ==
            QUERY_PATH_MAX_LEN)
        {
            command_line_message_put(&(MessageCfg){.id = "run.path-too-long",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"path"},
                                                   .values = (const char *const[]){args->paths_characters[at]},
                                                   .count = 1u});
            return 0;
        }
        // a run that has the file already keeps its own, because a step before this one in the course read or wrote it.
        // The disk's copy is older than the run's until the run ends and writes it
        char name[QUERY_PATH_MAX_LEN];
        EMBED_CALL(query_capacity_path_name_internal.by_name, QueryCapacityPathNameCtx, .top = args->run->writer.top,
                   .path = args->paths_characters[at], .name_out = name, .capacity = EMBED_SIZEOF(name));
        const unsigned char *bytes = EMBED_NULL;
        unsigned long long size = 0ULL;
        if (!EMBED_CALL(query_count_name_internal.writer_latest, QueryCountNameCtx, .writer = &args->run->writer,
                        .name = name, .bytes_u8s = &bytes, .size_pointer = &size))
        {
            const unsigned char *const mapped = platform_file_mapped(args->paths_characters[at], &size);
            if (mapped == EMBED_NULL)
            {
                command_line_message_put(&(MessageCfg){.id = "run.could-not-read-2",
                                                       .out = args->err_msg,
                                                       .names = (const char *const[]){"paths_characters"},
                                                       .values = (const char *const[]){args->paths_characters[at]},
                                                       .count = 1u});
                return 0;
            }
            const int appended = EMBED_CALL(query_name_bytes_internal.writer_append, QueryNameBytesCtx,
                                            .writer = &args->run->writer, .name = name, .bytes = mapped, .size = size,
                                            .priority = QRY_ORDINARY, .err_msg = args->err_msg);
            platform_file_unmapped(mapped, size);
            if (!appended)
            {
                return 0;
            }
        }
        if (args->run->read.count < args->run->read.capacity)
        {
            memor.cpy(&(MemoriaCfg){
                .dst = args->run->read.path[args->run->read.count],
                .src = args->paths_characters[at],
                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->paths_characters[at], .cap = POOL_BYTES}) + 1u});
            args->run->read.count += 1u;
        }
    }
    return 1;
}

void query_run_leave(const QueryCountErrMsgCtx *args)
{
    unsigned int count = args->count;
    for (unsigned int at = 0u; (at < count) && (args->run->left.count < args->run->left.capacity); at += 1u)
    {
        memor.cpy(&(MemoriaCfg){
            .dst = args->run->left.path[args->run->left.count],
            .src = args->paths_characters[at],
            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->paths_characters[at], .cap = POOL_BYTES}) + 1u});
        args->run->left.count += 1u;
    }
}

int query_run_stop(const QueryContextErrMsgRunCtx *args)
{
    g_platform_guard->buf_release(args->run->read.path, g_query_owner);
    args->run->read = (QueryPaths){EMBED_NULL, 0u, 0u};
    g_platform_guard->buf_release(args->run->left.path, g_query_owner);
    args->run->left = (QueryPaths){EMBED_NULL, 0u, 0u};
    // this process leaves the run's members before the call asks the writer to stop
    const unsigned long long process = args->run->process;
    args->run->process = 0ULL;
    if (process == 0ULL)
    {
        EMBED_CALL(query_err_msg_writer_internal.writer_part, QueryErrMsgWriterCtx, .writer_out = &args->run->writer);
        return 1;
    }
    EMBED_CALL(query_err_msg_writer_internal.writer_part, QueryErrMsgWriterCtx, .writer_out = &args->run->writer);
    const int stopped = EMBED_CALL(query_err_msg_writer_internal.writer_stop, QueryErrMsgWriterCtx,
                                   .writer_out = &args->run->writer, .err_msg = args->err_msg);
    PlatformProgram waited = {process, 0ULL};
    const long long ended = EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = &waited);
    EMBED_CALL(query_folder_max_internal.runs_prune, QueryFolderMaxCtx, .folder = args->run->folder,
               .max = query_retain_max());
    // A writer that ends with an exit other than 0 dropped a record or a file, and placed no file of the run
    if (ended != 0LL)
    {
        command_line_message_put(&(MessageCfg){.id = "run.not-whole",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"qry"},
                                               .values = (const char *const[]){args->run->writer.qry},
                                               .count = 1u});
        return 0;
    }
    return stopped;
}

int query_run_end(const QueryContextErrMsgRunCtx *args)
{
    for (unsigned int at = 0u; at < args->run->left.count; at += 1u)
    {
        char left[QUERY_LINE_MAX_LEN];
        VerbaLinea left_line = {left, EMBED_SIZEOF(left), 0ULL};
        mmgr_line_put(&left_line, "  ");
        if (!EMBED_CALL(query_path_bytes_size_internal.writer_leave, QueryPathBytesSizeCtx,
                        .writer = &args->run->writer, .path = args->run->left.path[at], .err_msg = &left_line) &&
            (mmgr_line_finish(&left_line) != 0ULL))
        {
            EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = args->context, .text = left);
        }
    }
    g_platform_guard->buf_release(args->run->left.path, g_query_owner);
    args->run->left = (QueryPaths){EMBED_NULL, 0u, 0u};
    if (!EMBED_CALL(query_context_err_msg_internal.leaves_settle, QueryContextErrMsgCtx, .run_read = args->run,
                    .leave = args->leave, .prompter = args->prompter, .context = args->context,
                    .err_msg = args->err_msg))
    {
        g_platform_guard->buf_release(args->run->read.path, g_query_owner);
        args->run->read = (QueryPaths){EMBED_NULL, 0u, 0u};
        g_platform_guard->buf_release(args->run->left.path, g_query_owner);
        args->run->left = (QueryPaths){EMBED_NULL, 0u, 0u};
        return 0;
    }
    return query_context_err_msg_run_internal.run_stop(args);
}
