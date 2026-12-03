// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// qry.c: a run read from its shared memory while its writer runs, and from its .qry where none does. Also its records
// of a name, joined, records appended to it, and the run that the window joins
#include "qry.h"
#include "../command_line/job_ring.h"
#include "../command_line/pool.h"
#include "../messages/messages.h"
#include "../text/json_tree.h"

// the code reads what a record contains for at max so many of its bytes, and in whole where it is at max so many. The
// max records that one read passes. A read of a run of any size takes a bounded capacity, and goes on from where it
// stopped at the next. Also the max runs viewed at once
#define CLI_TEXT_SMALL 4096ULL

#define CLI_TEXT_MAX 65536ULL

#define CLI_READ_MAX 4096u

// A run viewed while its writer writes: its path and its shared memory mapped
typedef struct
{
    char path[CLI_PATH_MAX_LEN];
    QryShared *run;
} CliView;

// the viewed runs, in a movable cell that grows as the window views more at once. Also the run that the window is a
// member of to append to, and the run that the window's own work goes to. A job of the query ring reads and writes
// each
static const CarcerMovableEntry *s_views;
static unsigned int s_views_capacity;
static char s_member[CLI_PATH_MAX_LEN];
static int s_membered;
static char s_window[CLI_PATH_MAX_LEN];
static int s_windowed;
static int s_window_read;

// The jobs that reach the views and the runs of the window, one at a time, on a claim and job ring of their own
static CliJobRing s_qry_jobs = CLI_JOB_RING_INIT(s_qry_jobs);

// `run` with `context` run as one job of the query ring
static void cli_qry_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_qry_jobs, run, context);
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
// The run at `path`, viewed while its writer writes. Its shared memory, or NULL where it writes no more or never made
// the run. A view stays pinned only while its run's writer writes. Each call lets go of every view whose writer
// stopped, whichever run it is of. The call runs in a job of the query ring
static QryShared *cli_view(const QryCtx *args)
{
    for (unsigned int at = 0u; at < s_views_capacity; at += 1u)
    {
        CliView view;
        memor.set(&(MemoriaCfg){.dst = &view, .val = 0, .bytes = sizeof(view)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_views, .offset = (embed_word)at * sizeof(view), .dst = &view, .bytes = sizeof(view)});
        if ((view.run != NULL) && !qry_member_viewed_writing(view.run))
        {
            qry_member_unshared(view.run);
            view.run = NULL;
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = s_views, .offset = (embed_word)at * sizeof(view), .src = &view, .bytes = sizeof(view)});
        }
    }
    unsigned int found = s_views_capacity;
    unsigned int free_view = s_views_capacity;
    for (unsigned int at = 0u; at < s_views_capacity; at += 1u)
    {
        CliView view;
        memor.set(&(MemoriaCfg){.dst = &view, .val = 0, .bytes = sizeof(view)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_views, .offset = (embed_word)at * sizeof(view), .dst = &view, .bytes = sizeof(view)});
        found = ((view.run != NULL) &&
                 (cellul.eq(&(CatenaFinitaCfg){.src = view.path, .other = args->path, .cap = CLI_POOL_BYTES})))
                    ? at
                    : found;
        free_view = ((view.run == NULL) && (free_view == s_views_capacity)) ? at : free_view;
    }
    // every view in use: the views' cell grown to twice its capacity, the first new view free
    if ((found == s_views_capacity) && (free_view == s_views_capacity))
    {
        const unsigned int capacity = (s_views_capacity != 0u) ? s_views_capacity * 2u : 4u;
        const CarcerMovableEntry *const grown =
            g_platform_guard->movable_buf_alloc((unsigned long long)capacity * sizeof(CliView), g_cli_runs_owner);
        if (grown != NULL)
        {
            for (unsigned int at = 0u; at < capacity; at += 1u)
            {
                // a view of the cell as it is, and a view with no run past them
                CliView view;
                memor.set(&(MemoriaCfg){.dst = &view, .val = 0, .bytes = sizeof(view)});
                if (at < s_views_capacity)
                {
                    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                        .cell = s_views, .offset = (embed_word)at * sizeof(view), .dst = &view, .bytes = sizeof(view)});
                }
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = grown, .offset = (embed_word)at * sizeof(view), .src = &view, .bytes = sizeof(view)});
            }
            if (s_views != NULL)
            {
                (void)g_platform_guard->movable_buf_release(s_views, g_cli_runs_owner);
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
        if ((run == NULL) || (free_view == s_views_capacity) ||
            (cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}) >= CLI_PATH_MAX_LEN))
        {
            if (run != NULL)
            {
                qry_member_unshared(run);
            }
            return NULL;
        }
        CliView view;
        memor.set(&(MemoriaCfg){.dst = &view, .val = 0, .bytes = sizeof(view)});
        memor.cpy(
            &(MemoriaCfg){.dst = view.path,
                          .src = args->path,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}) + 1u});
        view.run = run;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_views, .offset = (embed_word)free_view * sizeof(view), .src = &view, .bytes = sizeof(view)});
        found = free_view;
    }
    CliView viewed;
    memor.set(&(MemoriaCfg){.dst = &viewed, .val = 0, .bytes = sizeof(viewed)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_views, .offset = (embed_word)found * sizeof(viewed), .dst = &viewed, .bytes = sizeof(viewed)});
    if (qry_member_viewed_writing(viewed.run))
    {
        return viewed.run;
    }
    qry_member_unshared(viewed.run);
    viewed.run = NULL;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_views, .offset = (embed_word)found * sizeof(viewed), .src = &viewed, .bytes = sizeof(viewed)});
    return NULL;
}

// whether a record's name is `name`
EMBED_INLINE int cli_by_name(const QryCtx *args)
{
    return (args->record->name_length == cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_POOL_BYTES})) &&
           (memor.cmp(&(MemoriaCfg){
                .src = QRY_RECORD_NAME(args->record), .other = args->name, .bytes = args->record->name_length}) == 0);
}

static int cli_qry_joined_bytes_run(const CliQryPathOutCfg *args)
{
    QryShared *const run = EMBED_CALL(cli_view, QryCtx, .path = args->path);
    const QryRecord *record = NULL;
    if (run != NULL)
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
    const unsigned char *const bytes = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = args->path,
                                                  .size_pointer = &size, .owner = g_cli_runs_owner);
    unsigned long long at = 0ULL;
    while ((bytes != NULL) && qry_record_read(bytes, size, &at, &record))
    {
        mmgr_line_put_n(args->out, (const char *)QRY_RECORD_BLOB(record),
                        EMBED_CALL(cli_by_name, QryCtx, .record = record, .name = args->name) ? record->blob_length
                                                                                              : 0ULL);
    }
    g_platform_guard->persistent_buf_release((void *)(embed_word)bytes, g_cli_runs_owner);
    if ((bytes == NULL) || (at != size))
    {
        cli_message_put(&(CliMessageCfg){.id = "qry.cannot-read-all-run",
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
    const QryRecord *record = NULL;
    while (qry_record_read(args->data, args->size, &at, &record))
    {
        char name[CLI_NAME_MAX_LEN];
        VerbaLinea line = {name, sizeof(name), 0ULL};
        mmgr_line_put_n(&line, QRY_RECORD_NAME(record), record->name_length);
        mmgr_line_finish(&line);
        int seen = 0;
        unsigned int each = 0u;
        while (!seen && (each < count))
        {
            seen = cellul.eq(&(CatenaFinitaCfg){.src = args->names[each], .other = name, .cap = CLI_POOL_BYTES});
            each += 1u;
        }
        if (!seen && (count < args->capacity))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->names[count],
                                    .src = name,
                                    .bytes = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES}) + 1u});
            count += 1u;
        }
    }
    return count;
}

unsigned long long cli_qry_member_size(const CliQryOutCfg *args)
{
    unsigned long long at = 0ULL;
    unsigned long long joined = 0ULL;
    const QryRecord *record = NULL;
    while (qry_record_read(args->data, args->size, &at, &record))
    {
        joined += EMBED_CALL(cli_by_name, QryCtx, .record = record, .name = args->name) ? record->blob_length : 0ULL;
    }
    return joined;
}

void cli_qry_member_join(const CliQryOutCfg *args)
{
    unsigned long long at = 0ULL;
    const QryRecord *record = NULL;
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
        cli_message_put(&(CliMessageCfg){.id = "qry.not-priority-0-panic",
                                         .out = args->err_msg,
                                         .number_names = (const char *const[]){"priority"},
                                         .numbers = (const unsigned long long[]){(unsigned long long)(args->priority)},
                                         .number_count = 1u});
        return 0;
    }
    if (!s_membered || (!cellul.eq(&(CatenaFinitaCfg){.src = s_member, .other = args->path, .cap = CLI_POOL_BYTES})))
    {
        if (s_membered)
        {
            qry_member_parted();
            s_membered = 0;
        }
        if ((cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}) >= CLI_PATH_MAX_LEN) ||
            (qry_member_joined(args->path) == NULL))
        {
            cli_message_put(&(CliMessageCfg){.id = "qry.no-writer-runs-run",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"path"},
                                             .values = (const char *const[]){args->path},
                                             .count = 1u});
            return 0;
        }
        memor.cpy(
            &(MemoriaCfg){.dst = s_member,
                          .src = args->path,
                          .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}) + 1u});
        s_membered = 1;
    }
    const int appended = qry_member_append(args->name, bytes, args->size, args->priority) != 0ULL;
    if (!appended)
    {
        cli_message_put(&(CliMessageCfg){.id = "qry.not-record-type-run",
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
    if (qry_member_joined(args->path) == NULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "qry.no-writer-runs-run",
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

// the run that the window's work goes to, read from QRY the first time that a caller requests it. The read runs in a
// job of the query ring
static void cli_window_read(void)
{
    if (!s_window_read)
    {
        s_windowed = EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "QRY",
                                .value_out = s_window, .capacity = sizeof(s_window)) &&
                     (s_window[0] != '\0');
        s_window_read = 1;
    }
}

static int cli_qry_join_run(const CliQryCfg *args)
{
    cli_window_read();
    const int joined = s_windowed;
    memor.cpy(&(MemoriaCfg){
        .dst = args->path_out,
        .src = joined ? s_window : "",
        .bytes = cellul.len(&(CatenaFinitaCfg){.src = joined ? s_window : "", .cap = CLI_POOL_BYTES}) + 1u});
    return joined;
}

// One call of cli_qry_join as a job of the qry: its arguments, and its result as the job ends
typedef struct
{
    const CliQryCfg *args;
    int result;
} CliQryJobQryJoin;

// the job of cli_qry_join, run by the thread that holds the claim of the qry
static void cli_qry_join_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQryJobQryJoin *const call = (CliQryJobQryJoin *)context;
    call->result = cli_qry_join_run(call->args);
}

int cli_qry_join(const CliQryCfg *args)
{
    CliQryJobQryJoin call = {args, 0};
    cli_qry_run(cli_qry_join_job, &call);
    return call.result;
}

static void cli_qry_join_window_run(const CliQryPathPanickedCfg *args)
{
    s_window_read = 1;
    s_windowed = (args->path != NULL) &&
                 (cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}) < CLI_PATH_MAX_LEN);
    memor.cpy(&(MemoriaCfg){
        .dst = s_window,
        .src = s_windowed ? args->path : "",
        .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_windowed ? args->path : "", .cap = CLI_POOL_BYTES}) + 1u});
}

// One call of cli_qry_join_window as a job of the qry: its arguments, and its result as the job ends
typedef struct
{
    const CliQryPathPanickedCfg *args;
} CliQryJobQryJoinWindow;

// the job of cli_qry_join_window, run by the thread that holds the claim of the qry
static void cli_qry_join_window_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliQryJobQryJoinWindow *const call = (CliQryJobQryJoinWindow *)context;
    cli_qry_join_window_run(call->args);
}

void cli_qry_join_window(const CliQryPathPanickedCfg *args)
{
    CliQryJobQryJoinWindow call = {args};
    cli_qry_run(cli_qry_join_window_job, &call);
}

static int cli_qry_existing_run(const CliQryPathPanickedCfg *args)
{
    unsigned long long *panicked = args->panicked;
    const QryShared *const run = EMBED_CALL(cli_view, QryCtx, .path = args->path);
    *panicked = (run != NULL) ? qry_member_viewed_panicked(run) : 0ULL;
    return run != NULL;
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
    const QryRecord *record = NULL;
    unsigned long long at = args->from;
    unsigned long long sequence = args->sequence;
    *args->rest = 0ULL;
    if (run != NULL)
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
    const unsigned char *const bytes = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = args->path,
                                                  .size_pointer = &size, .owner = g_cli_runs_owner);
    while ((bytes != NULL) && qry_record_read(bytes, size, &at, &record))
    {
        EMBED_CALL(args->each, CliEachRecordCfg, .context = args->context, .record = record, .sequence = sequence);
        sequence += 1ULL;
    }
    *args->rest = ((bytes != NULL) && (size > at)) ? size - at : 0ULL;
    *args->next = at;
    g_platform_guard->persistent_buf_release((void *)(embed_word)bytes, g_cli_runs_owner);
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
