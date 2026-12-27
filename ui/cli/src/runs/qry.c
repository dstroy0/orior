// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qry.c: a run read from its shared memory while its writer runs, and from its .qry where none does. Also its records
// of a name, joined, records appended to it, and the run that the window joins
#include "qry.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"

// the code reads what a record contains for at max so many of its bytes, and in whole where it is at max so many. The
// max records that one read passes. A read of a run of any size takes a bounded capacity, and goes on from where it
// stopped at the next. Also the max runs viewed at once
#define CLI_TEXT_SMALL 4096ULL

#define CLI_TEXT_MAX 65536ULL

#define CLI_READ_MAX 4096u

// A run viewed while its writer writes: its path and its shared memory mapped
typedef struct
{
    char path[PATH_MAX_LEN];
    QryShared *run;
} CliView;

// the viewed runs, in a movable cell that grows as the window views more at once. Also the run that the window is a
// member of to append to. A job of the query ring reads and writes each
static const CarcerMovableEntry *s_views;
static unsigned int s_views_capacity;
static char s_member[PATH_MAX_LEN];
static int s_membered;

// The jobs that reach the views and the runs of the window, one at a time, on a claim and job ring of their own
static JobRing s_qry_jobs = JOB_RING_INIT(s_qry_jobs);

// `run` with `context` run as one job of the query ring
static void cli_qry_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_qry_jobs, run, context);
}

typedef struct
{
    const char *name;
    unsigned int length;
    unsigned int priority;
    unsigned long long size;
    VerbaLinea *out;
    unsigned long long sequence;
    const QryRecord *record;
    int first;
    const char *path;
} QryCtx;
// The run at `path`, viewed while its writer writes. Its shared memory, or EMBED_NULL where it writes no more or never
// made the run. A view stays pinned only while its run's writer writes. Each call lets go of every view whose writer
// stopped, whichever run it is of. The call runs in a job of the query ring
static QryShared *cli_view(const QryCtx *args)
{
    for (unsigned int at = 0u; at < s_views_capacity; at += 1u)
    {
        CliView view;
        memor.set(&(MemoriaCfg){.dst = &view, .val = 0, .bytes = EMBED_SIZEOF(view)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_views, .offset = (embed_word)at * EMBED_SIZEOF(view), .dst = &view, .bytes = EMBED_SIZEOF(view)});
        if ((view.run != EMBED_NULL) && !qry_member_viewed_writing(view.run))
        {
            qry_member_unshared(view.run);
            view.run = EMBED_NULL;
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_views,
                                                                          .offset = (embed_word)at * EMBED_SIZEOF(view),
                                                                          .src = &view,
                                                                          .bytes = EMBED_SIZEOF(view)});
        }
    }
    unsigned int found = s_views_capacity;
    unsigned int free_view = s_views_capacity;
    for (unsigned int at = 0u; at < s_views_capacity; at += 1u)
    {
        CliView view;
        memor.set(&(MemoriaCfg){.dst = &view, .val = 0, .bytes = EMBED_SIZEOF(view)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_views, .offset = (embed_word)at * EMBED_SIZEOF(view), .dst = &view, .bytes = EMBED_SIZEOF(view)});
        found = ((view.run != EMBED_NULL) &&
                 (cellul.eq(&(CatenaFinitaCfg){.src = view.path, .other = args->path, .cap = POOL_BYTES})))
                    ? at
                    : found;
        free_view = ((view.run == EMBED_NULL) && (free_view == s_views_capacity)) ? at : free_view;
    }
    // every view in use: the views' cell grown to twice its capacity, the first new view free
    if ((found == s_views_capacity) && (free_view == s_views_capacity))
    {
        const unsigned int capacity = (s_views_capacity != 0u) ? s_views_capacity * 2u : 4u;
        const CarcerMovableEntry *const grown =
            g_platform_guard->movable_buf_alloc((unsigned long long)capacity * EMBED_SIZEOF(CliView), g_runs_owner);
        if (grown != EMBED_NULL)
        {
            for (unsigned int at = 0u; at < capacity; at += 1u)
            {
                // a view of the cell as it is, and a view with no run past them
                CliView view;
                memor.set(&(MemoriaCfg){.dst = &view, .val = 0, .bytes = EMBED_SIZEOF(view)});
                if (at < s_views_capacity)
                {
                    (void)g_platform_guard->movable_buf_read(
                        &(CarcerMovableCfg){.cell = s_views,
                                            .offset = (embed_word)at * EMBED_SIZEOF(view),
                                            .dst = &view,
                                            .bytes = EMBED_SIZEOF(view)});
                }
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = grown,
                                        .offset = (embed_word)at * EMBED_SIZEOF(view),
                                        .src = &view,
                                        .bytes = EMBED_SIZEOF(view)});
            }
            if (s_views != EMBED_NULL)
            {
                (void)g_platform_guard->movable_buf_release(s_views, g_runs_owner);
            }
            free_view = s_views_capacity;
            s_views = grown;
            s_views_capacity = capacity;
            found = capacity;
        }
    }
    if (found == s_views_capacity)
    {
        QryShared *const run = qry_member_shared(args->path);
        if ((run == EMBED_NULL) || (free_view == s_views_capacity) ||
            (cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) >= PATH_MAX_LEN))
        {
            if (run != EMBED_NULL)
            {
                qry_member_unshared(run);
            }
            return EMBED_NULL;
        }
        CliView view;
        memor.set(&(MemoriaCfg){.dst = &view, .val = 0, .bytes = EMBED_SIZEOF(view)});
        memor.cpy(&(MemoriaCfg){.dst = view.path,
                                .src = args->path,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u});
        view.run = run;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (embed_word)free_view * EMBED_SIZEOF(view),
                                .src = &view,
                                .bytes = EMBED_SIZEOF(view)});
        found = free_view;
    }
    CliView viewed;
    memor.set(&(MemoriaCfg){.dst = &viewed, .val = 0, .bytes = EMBED_SIZEOF(viewed)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_views,
                                                                 .offset = (embed_word)found * EMBED_SIZEOF(viewed),
                                                                 .dst = &viewed,
                                                                 .bytes = EMBED_SIZEOF(viewed)});
    if (qry_member_viewed_writing(viewed.run))
    {
        return viewed.run;
    }
    qry_member_unshared(viewed.run);
    viewed.run = EMBED_NULL;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_views,
                                                                  .offset = (embed_word)found * EMBED_SIZEOF(viewed),
                                                                  .src = &viewed,
                                                                  .bytes = EMBED_SIZEOF(viewed)});
    return EMBED_NULL;
}

// whether a record's name is `name`
EMBED_INLINE int cli_by_name(const QryCtx *args)
{
    return (args->record->name_length == cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES})) &&
           (memor.cmp(&(MemoriaCfg){
                .src = QRY_RECORD_NAME(args->record), .other = args->name, .bytes = args->record->name_length}) == 0);
}

static int cli_qry_joined_bytes_run(const CliQryPathOutCfg *args)
{
    QryShared *const run = EMBED_CALL(cli_view, QryCtx, .path = args->path);
    const QryRecord *record = EMBED_NULL;
    if (run != EMBED_NULL)
    {
        unsigned long long at = 0ULL;
        while (qry_member_viewed_read(run, &at, &record))
        {
            mmgr_line_put_n(args->out, (const char *)QRY_RECORD_BLOB(record),
                            EMBED_CALL(cli_by_name, QryCtx, .record = record, .name = args->name) ? record->blob_length
                                                                                                  : 0ULL);
        }
        return 1;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->path,
                                                  .size_pointer = &size, .owner = g_runs_owner);
    unsigned long long at = 0ULL;
    while ((bytes != EMBED_NULL) && qry_record_read(bytes, size, &at, &record))
    {
        mmgr_line_put_n(args->out, (const char *)QRY_RECORD_BLOB(record),
                        EMBED_CALL(cli_by_name, QryCtx, .record = record, .name = args->name) ? record->blob_length
                                                                                              : 0ULL);
    }
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_runs_owner);
    if ((bytes == EMBED_NULL) || (at != size))
    {
        command_line_message_put(&(MessageCfg){.id = "qry.cannot-read-all-run",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

// One call of cli_qry_joined_bytes as a job of the qry: its arguments, and its result as the job ends
typedef struct
{
    const CliQryPathOutCfg *args;
    int result;
} CliQryJobQryJoinedBytes;

// the job of cli_qry_joined_bytes, run by the thread that holds the claim of the qry
static void cli_qry_joined_bytes_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQryJobQryJoinedBytes *const call = (CliQryJobQryJoinedBytes *)context;
    call->result = cli_qry_joined_bytes_run(call->args);
}

int cli_qry_joined_bytes(const CliQryPathOutCfg *args)
{
    CliQryJobQryJoinedBytes call = {args, 0};
    cli_qry_run(cli_qry_joined_bytes_job, &call);
    return call.result;
}

unsigned int cli_qry_member_names(const CliQryDataCfg *args)
{
    unsigned int count = 0u;
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    while (qry_record_read(args->data, args->size, &at, &record))
    {
        char name[NAME_MAX_LEN];
        VerbaLinea line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put_n(&line, QRY_RECORD_NAME(record), record->name_length);
        mmgr_line_finish(&line);
        int seen = 0;
        unsigned int each = 0u;
        while (!seen && (each < count))
        {
            seen = cellul.eq(&(CatenaFinitaCfg){.src = args->names[each], .other = name, .cap = POOL_BYTES});
            each += 1u;
        }
        if (!seen && (count < args->capacity))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->names[count],
                                    .src = name,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}) + 1u});
            count += 1u;
        }
    }
    return count;
}

unsigned long long cli_qry_member_size(const CliQryOutCfg *args)
{
    unsigned long long at = 0ULL;
    unsigned long long joined = 0ULL;
    const QryRecord *record = EMBED_NULL;
    while (qry_record_read(args->data, args->size, &at, &record))
    {
        joined += EMBED_CALL(cli_by_name, QryCtx, .record = record, .name = args->name) ? record->blob_length : 0ULL;
    }
    return joined;
}

void cli_qry_member_join(const CliQryOutCfg *args)
{
    unsigned long long at = 0ULL;
    const QryRecord *record = EMBED_NULL;
    while (qry_record_read(args->data, args->size, &at, &record))
    {
        mmgr_line_put_n(args->out, (const char *)QRY_RECORD_BLOB(record),
                        EMBED_CALL(cli_by_name, QryCtx, .record = record, .name = args->name) ? record->blob_length
                                                                                              : 0ULL);
    }
}

static int cli_qry_append_run(const CliQryPathCfg *args)
{
    const void *bytes = args->bytes;
    if (args->priority > QRY_ORDINARY)
    {
        command_line_message_put(
            &(MessageCfg){.id = "qry.not-priority-0-panic",
                          .out = args->err_msg,
                          .number_names = (const char *const[]){"priority"},
                          .numbers = (const unsigned long long[]){(unsigned long long)(args->priority)},
                          .number_count = 1u});
        return 0;
    }
    if (!s_membered || (!cellul.eq(&(CatenaFinitaCfg){.src = s_member, .other = args->path, .cap = POOL_BYTES})))
    {
        if (s_membered)
        {
            qry_member_parted();
            s_membered = 0;
        }
        if ((cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) >= PATH_MAX_LEN) ||
            (qry_member_joined(args->path) == EMBED_NULL))
        {
            command_line_message_put(&(MessageCfg){.id = "qry.no-writer-runs-run",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"path"},
                                                   .values = (const char *const[]){args->path},
                                                   .count = 1u});
            return 0;
        }
        memor.cpy(&(MemoriaCfg){.dst = s_member,
                                .src = args->path,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u});
        s_membered = 1;
    }
    const int appended = qry_member_append(args->name, bytes, args->size, args->priority) != 0ULL;
    if (!appended)
    {
        command_line_message_put(&(MessageCfg){.id = "qry.not-record-type-run",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){args->name},
                                               .count = 1u});
    }
    return appended;
}

// One call of cli_qry_append as a job of the qry: its arguments, and its result as the job ends
typedef struct
{
    const CliQryPathCfg *args;
    int result;
} CliQryJobQryAppend;

// the job of cli_qry_append, run by the thread that holds the claim of the qry
static void cli_qry_append_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQryJobQryAppend *const call = (CliQryJobQryAppend *)context;
    call->result = cli_qry_append_run(call->args);
}

int cli_qry_append(const CliQryPathCfg *args)
{
    CliQryJobQryAppend call = {args, 0};
    cli_qry_run(cli_qry_append_job, &call);
    return call.result;
}

int cli_qry_ready(const CliQryPathPanickedCfg *args)
{
    for (unsigned int tried = 0u; tried < 3000u; tried += 1u)
    {
        unsigned long long panicked = 0ULL;
        const int viewed = cli_qry_existing(&(CliQryPathPanickedCfg){.path = args->path, .panicked = &panicked});
        if (viewed)
        {
            return 1;
        }
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 10u);
    }
    return 0;
}

static int cli_qry_stop_run(const CliQryPathOutCfg *args)
{
    if (s_membered)
    {
        qry_member_parted();
        s_membered = 0;
    }
    if (qry_member_joined(args->path) == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "qry.no-writer-runs-run",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){args->path},
                                               .count = 1u});
        return 0;
    }
    qry_member_stopped();
    qry_member_parted();
    return 1;
}

// One call of cli_qry_stop as a job of the qry: its arguments, and its result as the job ends
typedef struct
{
    const CliQryPathOutCfg *args;
    int result;
} CliQryJobQryStop;

// the job of cli_qry_stop, run by the thread that holds the claim of the qry
static void cli_qry_stop_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQryJobQryStop *const call = (CliQryJobQryStop *)context;
    call->result = cli_qry_stop_run(call->args);
}

int cli_qry_stop(const CliQryPathOutCfg *args)
{
    CliQryJobQryStop call = {args, 0};
    cli_qry_run(cli_qry_stop_job, &call);
    return call.result;
}

static int cli_qry_existing_run(const CliQryPathPanickedCfg *args)
{
    unsigned long long *panicked = args->panicked;
    const QryShared *const run = EMBED_CALL(cli_view, QryCtx, .path = args->path);
    *panicked = (run != EMBED_NULL) ? qry_member_viewed_panicked(run) : 0ULL;
    return run != EMBED_NULL;
}

// One call of cli_qry_existing as a job of the qry: its arguments, and its result as the job ends
typedef struct
{
    const CliQryPathPanickedCfg *args;
    int result;
} CliQryJobQryExisting;

// the job of cli_qry_existing, run by the thread that holds the claim of the qry
static void cli_qry_existing_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQryJobQryExisting *const call = (CliQryJobQryExisting *)context;
    call->result = cli_qry_existing_run(call->args);
}

int cli_qry_existing(const CliQryPathPanickedCfg *args)
{
    CliQryJobQryExisting call = {args, 0};
    cli_qry_run(cli_qry_existing_job, &call);
    return call.result;
}

static int cli_qry_records_run(const CliQryPathFromEachCfg *args)
{
    QryShared *const run = EMBED_CALL(cli_view, QryCtx, .path = args->path);
    const QryRecord *record = EMBED_NULL;
    unsigned long long at = args->from;
    unsigned long long sequence = args->sequence;
    *args->rest = 0ULL;
    if (run != EMBED_NULL)
    {
        while (qry_member_viewed_read(run, &at, &record))
        {
            EMBED_CALL(args->each, CliEachRecordCfg, .context = args->context, .record = record, .sequence = sequence);
            sequence += 1ULL;
        }
        *args->next = at;
        return 1;
    }
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->path,
                                                  .size_pointer = &size, .owner = g_runs_owner);
    while ((bytes != EMBED_NULL) && qry_record_read(bytes, size, &at, &record))
    {
        EMBED_CALL(args->each, CliEachRecordCfg, .context = args->context, .record = record, .sequence = sequence);
        sequence += 1ULL;
    }
    *args->rest = ((bytes != EMBED_NULL) && (size > at)) ? size - at : 0ULL;
    *args->next = at;
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_runs_owner);
    return 0;
}

// One call of cli_qry_records as a job of the qry: its arguments, and its result as the job ends
typedef struct
{
    const CliQryPathFromEachCfg *args;
    int result;
} CliQryJobQryRecords;

// the job of cli_qry_records, run by the thread that holds the claim of the qry
static void cli_qry_records_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQryJobQryRecords *const call = (CliQryJobQryRecords *)context;
    call->result = cli_qry_records_run(call->args);
}

int cli_qry_records(const CliQryPathFromEachCfg *args)
{
    CliQryJobQryRecords call = {args, 0};
    cli_qry_run(cli_qry_records_job, &call);
    return call.result;
}
