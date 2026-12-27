// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// servers_problems.c: the problems: each file's diagnostics, worst first. A file's report, when it comes again, takes
// the whole place of the last.
//
// A report comes on the thread that read it, decoded once where the servers store it (servers_start.c). That thread
// builds the file's head and puts it in a movable cell. A job of the problems' job ring adds the cell to the reports
// that wait. The thread sleeps while CLI_PROBLEMS_WAITING reports wait.
//
// At each step, a job builds the table over the reports that wait, in the order of their jobs. The table is one movable
// cell of the files' heads. The job releases the last table and the report that each report replaces. Only a job of
// the ring reads and writes the problems.
//
// A press on a row closes a file's rows, or points to the file and the place of a diagnostic. The tree's check starts
// and stops here.
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/develop/servers/servers_internal.h"

#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/text/text.h"
#include "../editor/files.h"

// the severity that counts as an error
#define CLI_PROBLEMS_ERROR 1u

// the reports that wait for a step at once. A reporting thread sleeps while this many wait
#define CLI_PROBLEMS_WAITING 32u

// what the job of a report answers: the report waits, every place is full, or the problems take no report
#define CLI_PROBLEMS_PLACED 0u
#define CLI_PROBLEMS_FULL 1u
#define CLI_PROBLEMS_CLOSED 2u

// One file's problems, a record of the table's cell. It holds the token of its report's cell, the place its name
// starts in its path, and how many of its diagnostics are errors. Last, whether a press closed its rows
typedef struct
{
    const CarcerMovableEntry *report;
    unsigned long long name;
    unsigned int errors;
    int closed;
} ServersProblemFile;

// the max bytes of a diagnostic's message a row shows
#define CLI_PROBLEMS_MESSAGE 4096u

// the place in the table's cell of the file `at_`
#define CLI_PROBLEMS_FILE_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(ServersProblemFile))

// A report that waits for a step, in a movable cell. It holds the file's path, and its head where it has diagnostics.
// `has_file` is 0 where the report takes the file out
typedef struct
{
    char path[PATH_MAX_LEN];
    ServersProblemFile file;
    int has_file;
} ServersProblemsReport;

// The problems, which only a job of their ring reads and writes. They hold the reports that wait for a step and their
// count, and whether the problems are open to reports. Then the table's cell, EMBED_NULL for none, the files in it in
// the order their reports last came, and their errors. Then the check's progress as its last step read it.
//
// Outside the ring lies the wake that a reporting thread sleeps on while every place is full. Then the check's progress
// as its last report gave it, and what wakes the view's thread as a report comes
typedef struct
{
    const CarcerMovableEntry *waiting[CLI_PROBLEMS_WAITING];
    unsigned int waits;
    int open;
    const CarcerMovableEntry *table;
    unsigned int count;
    unsigned int errors;
    unsigned long long done;
    unsigned long long total;
    Wake room;
    embed_atomic_u64 check_done;
    embed_atomic_u64 check_total;
    embed_atomic_uptr woken;
} ServersProblems;

// One report as a job: its cell, and what the job answers
typedef struct
{
    const CarcerMovableEntry *cell;
    unsigned int answer;
} ProblemsReportJob;

typedef struct
{
    unsigned int at;
    const CarcerMovableEntry *report;
    char *out;
    const ServerStoredDiagnostic *item;
    unsigned long long capacity;
    ServersProblemFile *file;
    const ServersProblemFile *file_read;
    const char *path;
    int has_file;
    unsigned int *found;
    unsigned int *count;
    unsigned int *errors;
} ProblemsCtx;

static ServersProblems s_problems = {.room = WAKE_INIT};

// the job ring of the problems
static JobRing s_problems_jobs = JOB_RING_INIT(s_problems_jobs);

// two diagnostics in the order displayed: the worse first, then the earlier
static int problems_order(const void *one, const void *other)
{
    const ServerStoredDiagnostic *const first = (const ServerStoredDiagnostic *)one;
    const ServerStoredDiagnostic *const second = (const ServerStoredDiagnostic *)other;
    if (first->severity != second->severity)
    {
        return (first->severity < second->severity) ? -1 : 1;
    }
    if (first->from_line != second->from_line)
    {
        return (first->from_line < second->from_line) ? -1 : 1;
    }
    if (first->from_col != second->from_col)
    {
        return (first->from_col < second->from_col) ? -1 : 1;
    }
    return 0;
}

// the file `at` of the table, read out of the table's cell
static ServersProblemFile problems_file_at(const ProblemsCtx *args)
{
    ServersProblemFile file = {EMBED_NULL, 0ULL, 0u, 0};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_problems.table, .offset = CLI_PROBLEMS_FILE_AT(args->at), .dst = &file, .bytes = EMBED_SIZEOF(file)});
    return file;
}

// the path of a report read out of its cell into `out`, PATH_MAX_LEN bytes: its length
static unsigned long long problems_path(const ProblemsCtx *args)
{
    ServerReportHead head = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->report, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    const unsigned long long length = g_platform_guard->movable_buf_measure(
        &(CarcerMovableCfg){.cell = args->report, .offset = head.path_at, .bytes = PATH_MAX_LEN - 1ULL});
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->report, .offset = head.path_at, .dst = args->out, .bytes = length});
    args->out[length] = '\0';
    return length;
}

// the message of the diagnostic `item` read out of its report's cell into `out`, `capacity` bytes, cut to the first
// line and to what fits: its length
static unsigned long long problems_message(const ProblemsCtx *args)
{
    const unsigned long long length =
        (args->item->message_length < (args->capacity - 1ULL)) ? args->item->message_length : (args->capacity - 1ULL);
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->report, .offset = args->item->message_at, .dst = args->out, .bytes = length});
    args->out[length] = '\0';
    return length;
}

// The head of a file whose report has diagnostics. The build cuts each message to its first line where it lies. It
// writes the diagnostics back into the report's cell in the order on the screen. It counts the errors and finds the
// name from the path's end
static void problems_file_built(const ProblemsCtx *args)
{
    args->file->report = args->report;
    args->file->errors = 0u;
    args->file->closed = 0;
    ServerReportHead head = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->report, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    // the diagnostics read into a cell of this call, cut, sorted and written back
    ServerStoredDiagnostic *const items = g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)head.count + 1ULL) * EMBED_SIZEOF(ServerStoredDiagnostic), g_servers_owner);
    for (unsigned int at = 0u; (items != EMBED_NULL) && (at < head.count); at += 1u)
    {
        items[at] = (ServerStoredDiagnostic){0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->report,
                                                                     .offset = SERVER_REPORT_ITEM_AT(at),
                                                                     .dst = &items[at],
                                                                     .bytes = EMBED_SIZEOF(items[at])});
        char message[CLI_PROBLEMS_MESSAGE];
        const unsigned long long read =
            EMBED_CALL(problems_message, ProblemsCtx, .report = args->report, .item = &items[at], .out = message,
                       .capacity = EMBED_SIZEOF(message));
        const unsigned long long line = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = message,
                                                   .at = 0ULL, .size = read, .set = "\n");
        items[at].message_length = (line < read) ? line : items[at].message_length;
        args->file->errors += (items[at].severity == CLI_PROBLEMS_ERROR) ? 1u : 0u;
    }
    if (items != EMBED_NULL)
    {
        EMBED_CALL(sort_records, SortRecordsCfg, .base = items, .count = head.count, .size = EMBED_SIZEOF(items[0]),
                   .order = problems_order);
        for (unsigned int at = 0u; at < head.count; at += 1u)
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->report,
                                                                          .offset = SERVER_REPORT_ITEM_AT(at),
                                                                          .src = &items[at],
                                                                          .bytes = EMBED_SIZEOF(items[at])});
        }
    }
    g_platform_guard->buf_release(items, g_servers_owner);
    char path[PATH_MAX_LEN];
    const unsigned long long length = EMBED_CALL(problems_path, ProblemsCtx, .report = args->report, .out = path);
    args->file->name =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path, .at = length, .set = "/\\");
}

// whether the report `report` is of the file at `path`
static int problems_report_is(const ProblemsCtx *args)
{
    ServerReportHead head = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->report, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN});
    return g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
               .cell = args->report, .offset = head.path_at, .src = args->path, .bytes = length + 1ULL}) == 0;
}

// The table with the file of `path` taken out, and `file` put at the end where `has_file`. The place of the file of
// `path` goes into `found`, the count where none did. The new table's files and errors go into `count` and `errors`.
// Returns the new table's cell, or EMBED_NULL where nothing changes or the pool has no cell for it
static const CarcerMovableEntry *problems_table_built(const ProblemsCtx *args)
{
    const unsigned int had = s_problems.count;
    *args->found = had;
    for (unsigned int at = 0u; at < had; at += 1u)
    {
        const ServersProblemFile one = EMBED_CALL(problems_file_at, ProblemsCtx, .at = at);
        if (EMBED_CALL(problems_report_is, ProblemsCtx, .report = one.report, .path = args->path))
        {
            *args->found = at;
            break;
        }
    }
    if ((*args->found == had) && !args->has_file)
    {
        return EMBED_NULL;
    }
    const CarcerMovableEntry *const built =
        g_platform_guard->movable_buf_alloc(CLI_PROBLEMS_FILE_AT(had + 1u), g_servers_owner);
    if (built == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    *args->count = 0u;
    *args->errors = 0u;
    for (unsigned int at = 0u; at < had; at += 1u)
    {
        if (at != *args->found)
        {
            const ServersProblemFile one = EMBED_CALL(problems_file_at, ProblemsCtx, .at = at);
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = built, .offset = CLI_PROBLEMS_FILE_AT(*args->count), .src = &one, .bytes = EMBED_SIZEOF(one)});
            *args->errors += one.errors;
            *args->count += 1u;
        }
    }
    if (args->has_file)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = built,
                                                                      .offset = CLI_PROBLEMS_FILE_AT(*args->count),
                                                                      .src = args->file_read,
                                                                      .bytes = EMBED_SIZEOF(*args->file_read)});
        *args->errors += args->file_read->errors;
        *args->count += 1u;
    }
    return built;
}

// the view's thread woken, where the problems have a wake
static void problems_woken(void)
{
    // Explicit cast reads the word as the function pointer stored in it
    void (*const woken)(void) = (void (*)(void))(embed_word)EMBED_CALL(
        embed_atomic_uptr_table.load, EmbedAtomicUptrLoadCfg, .word = &s_problems.woken);
    if (woken != EMBED_NULL)
    {
        woken();
    }
}

// From the thread that read it: an event that a server sent with no request. The edits that it asks the window to
// write wait for the window's thread, and the window wakes to take them
static void problems_emitted(const EachEventJsonSizeCfg *args)
{
    servers_edits_wait(args);
    problems_woken();
}

// The job of a report: the report's cell added to those that wait. The answer is CLI_PROBLEMS_FULL where every place
// is full, and CLI_PROBLEMS_CLOSED where the problems take no report
static void problems_waited(void *context)
{
    ProblemsReportJob *const job = context;
    if (!s_problems.open)
    {
        job->answer = CLI_PROBLEMS_CLOSED;
        return;
    }
    if (s_problems.waits == CLI_PROBLEMS_WAITING)
    {
        job->answer = CLI_PROBLEMS_FULL;
        return;
    }
    s_problems.waiting[s_problems.waits] = job->cell;
    s_problems.waits += 1u;
    job->answer = CLI_PROBLEMS_PLACED;
}

// From any thread: a file's report taken, and its head built where it has diagnostics. A job adds the report to those
// that wait, and this thread sleeps while every place is full. A report that comes after the problems close goes back
static void problems_reported(const ServerDiagnosticsCfg *args)
{
    ServersProblemsReport report = {{0}, {EMBED_NULL, 0ULL, 0u, 0}, 0};
    ServerReportHead head = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->report, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    if ((args->report != EMBED_NULL) && (head.count != 0u) && (args->taken != EMBED_NULL))
    {
        EMBED_CALL(problems_file_built, ProblemsCtx, .report = args->report, .file = &report.file);
        report.has_file = 1;
        *args->taken = 1;
    }
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(report), g_servers_owner);
    if (cell == EMBED_NULL)
    {
        if (report.has_file)
        {
            servers_report_release(&(ServersReportCfg){.report = report.file.report});
        }
        return;
    }
    VerbaLinea path = {report.path, EMBED_SIZEOF(report.path), 0ULL};
    mmgr_line_put(&path, args->path);
    (void)mmgr_line_finish(&path);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &report, .bytes = EMBED_SIZEOF(report)});
    ProblemsReportJob job = {cell, CLI_PROBLEMS_FULL};
    while (job.answer == CLI_PROBLEMS_FULL)
    {
        const unsigned int room = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_problems.room);
        job_ring_run(&s_problems_jobs, problems_waited, &job);
        if (job.answer == CLI_PROBLEMS_FULL)
        {
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_problems.room, .seen = room);
        }
    }
    if (job.answer == CLI_PROBLEMS_CLOSED)
    {
        if (report.has_file)
        {
            servers_report_release(&(ServersReportCfg){.report = report.file.report});
        }
        (void)g_platform_guard->movable_buf_release(cell, g_servers_owner);
        return;
    }
    problems_woken();
}

// from any thread: how far the tree's check is
static void problems_check_moved(const ServerCheckCfg *args)
{
    EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &s_problems.check_done,
               .value = args->done);
    EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &s_problems.check_total,
               .value = args->total);
    problems_woken();
}

ServersSink servers_problems_sink(const ServersProblemsCfg *args)
{
    ServersSink sink;
    memor.set(&(MemoriaCfg){.dst = &sink, .val = 0, .bytes = EMBED_SIZEOF(sink)});
    sink.diagnostics = problems_reported;
    sink.check_moved = problems_check_moved;
    sink.emit = problems_emitted;
    VerbaLinea tree = {sink.tree, EMBED_SIZEOF(sink.tree), 0ULL};
    mmgr_line_put(&tree, (args->root != EMBED_NULL) ? args->root : "");
    (void)mmgr_line_finish(&tree);
    return sink;
}

// the job of the problems' start: no table, no report that waits, and the problems open to reports
static void problems_begin_job(void *context)
{
    (void)context;
    s_problems.waits = 0u;
    s_problems.table = EMBED_NULL;
    s_problems.count = 0u;
    s_problems.errors = 0u;
    s_problems.done = 0ULL;
    s_problems.total = 0ULL;
    s_problems.open = 1;
}

void servers_problems_begin(void (*woken)(void))
{
    EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &s_problems.check_done, .value = 0ULL);
    EMBED_CALL(embed_atomic_u64_table.store, EmbedAtomicU64StoreCfg, .word = &s_problems.check_total, .value = 0ULL);
    // Explicit cast stores the function pointer as the word that holds it
    EMBED_CALL(embed_atomic_uptr_table.store, EmbedAtomicUptrStoreCfg, .word = &s_problems.woken,
               .value = (embed_atomic_uptr_value)(embed_word)woken);
    job_ring_run(&s_problems_jobs, problems_begin_job, EMBED_NULL);
}

// In a job: every report that waits, in the order of its job, and the table built over it. The table's cell and the
// report each replaces go back, and so does each report's cell. Returns whether a report changed the table
static int problems_taken(void)
{
    int moved = 0;
    for (unsigned int at = 0u; at < s_problems.waits; at += 1u)
    {
        const CarcerMovableEntry *const cell = s_problems.waiting[at];
        ServersProblemsReport report;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &report, .bytes = EMBED_SIZEOF(report)});
        unsigned int found = 0u;
        unsigned int count = 0u;
        unsigned int errors = 0u;
        const CarcerMovableEntry *const built =
            EMBED_CALL(problems_table_built, ProblemsCtx, .path = report.path, .file_read = &report.file,
                       .has_file = report.has_file, .found = &found, .count = &count, .errors = &errors);
        if (built != EMBED_NULL)
        {
            if (found < s_problems.count)
            {
                servers_report_release(
                    &(ServersReportCfg){.report = EMBED_CALL(problems_file_at, ProblemsCtx, .at = found).report});
            }
            if (s_problems.table != EMBED_NULL)
            {
                (void)g_platform_guard->movable_buf_release(s_problems.table, g_servers_owner);
            }
            s_problems.table = built;
            s_problems.count = count;
            s_problems.errors = errors;
            moved = 1;
        }
        else if (report.has_file)
        {
            servers_report_release(&(ServersReportCfg){.report = report.file.report});
        }
        (void)g_platform_guard->movable_buf_release(cell, g_servers_owner);
    }
    s_problems.waits = 0u;
    return moved;
}

// One servers_problems_step as a job: what the job gives back
typedef struct
{
    int out;
} ProblemsStepJob;

// the job of a step: the table built over the reports that wait, and the check's progress read. 1 where either moved
static void problems_step_job(void *context)
{
    ProblemsStepJob *const job = context;
    int moved = problems_taken();
    const unsigned long long total =
        EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_problems.check_total);
    const unsigned long long done =
        EMBED_CALL(embed_atomic_u64_table.load, EmbedAtomicU64LoadCfg, .word = &s_problems.check_done);
    moved = moved || (done != s_problems.done) || (total != s_problems.total);
    s_problems.done = done;
    s_problems.total = total;
    job->out = moved;
}

int servers_problems_step(void)
{
    ProblemsStepJob job = {0};
    job_ring_run(&s_problems_jobs, problems_step_job, &job);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_problems.room);
    return job.out;
}

// The job of the problems' end: the problems closed to reports, and the reports that wait taken. Then every report and
// the table go back
static void problems_end_job(void *context)
{
    (void)context;
    s_problems.open = 0;
    (void)problems_taken();
    for (unsigned int at = 0u; at < s_problems.count; at += 1u)
    {
        servers_report_release(
            &(ServersReportCfg){.report = EMBED_CALL(problems_file_at, ProblemsCtx, .at = at).report});
    }
    if (s_problems.table != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_problems.table, g_servers_owner);
    }
    s_problems.table = EMBED_NULL;
    s_problems.count = 0u;
    s_problems.errors = 0u;
}

void servers_problems_end(void)
{
    servers_stop_check();
    job_ring_run(&s_problems_jobs, problems_end_job, EMBED_NULL);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_problems.room);
    EMBED_CALL(embed_atomic_uptr_table.store, EmbedAtomicUptrStoreCfg, .word = &s_problems.woken, .value = 0u);
}

// One servers_problems_counts as a job: what the job gives back
typedef struct
{
    ProblemsCounts counts;
} ProblemsCountsJob;

static void problems_counts_job(void *context)
{
    ProblemsCountsJob *const job = context;
    ProblemsCounts counts = {0u, 0u, s_problems.errors, s_problems.done, s_problems.total, 0u};
    for (unsigned int at = 0u; at < s_problems.count; at += 1u)
    {
        const ServersProblemFile file = EMBED_CALL(problems_file_at, ProblemsCtx, .at = at);
        ServerReportHead head = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = file.report, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
        counts.files += 1u;
        counts.items += head.count;
        counts.rows += 1u + (file.closed ? 0u : head.count);
    }
    job->counts = counts;
}

ProblemsCounts servers_problems_counts(void)
{
    ProblemsCountsJob job = {{0u, 0u, 0u, 0ULL, 0ULL, 0u}};
    job_ring_run(&s_problems_jobs, problems_counts_job, &job);
    return job.counts;
}

// One servers_problems_checking as a job: what the job gives back
typedef struct
{
    int out;
} ProblemsCheckingJob;

// the job of the check's state: whether the tree's check runs, as the last step read it
static void problems_checking_job(void *context)
{
    ProblemsCheckingJob *const job = context;
    job->out = (s_problems.total != 0ULL) && (s_problems.done < s_problems.total);
}

int servers_problems_checking(void)
{
    ProblemsCheckingJob job = {0};
    job_ring_run(&s_problems_jobs, problems_checking_job, &job);
    return job.out;
}

// the row `at` read into `row`, in a job
static int problems_row_run(const ServersProblemsCfg *args)
{
    // the row reads its texts out of the report's cell into the problems' own buffers, which last until the next row
    static char s_path[PATH_MAX_LEN];
    static char s_message[CLI_PROBLEMS_MESSAGE];
    unsigned int first = 0u;
    for (unsigned int place = 0u; place < s_problems.count; place += 1u)
    {
        const ServersProblemFile file = EMBED_CALL(problems_file_at, ProblemsCtx, .at = place);
        ServerReportHead head = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = file.report, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
        const unsigned int under = file.closed ? 0u : head.count;
        if (args->at == first)
        {
            (void)EMBED_CALL(problems_path, ProblemsCtx, .report = file.report, .out = s_path);
            *args->row = (ProblemRow){1,
                                      s_path,
                                      s_path + file.name,
                                      (file.name != 0ULL) ? (file.name - 1ULL) : 0ULL,
                                      head.count,
                                      file.closed,
                                      0u,
                                      "",
                                      0ULL,
                                      0ULL,
                                      0ULL};
            return 1;
        }
        if (args->at < (first + 1u + under))
        {
            ServerStoredDiagnostic item = {0};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = file.report,
                                    .offset = SERVER_REPORT_ITEM_AT(args->at - first - 1u),
                                    .dst = &item,
                                    .bytes = EMBED_SIZEOF(item)});
            (void)EMBED_CALL(problems_path, ProblemsCtx, .report = file.report, .out = s_path);
            const unsigned long long length =
                EMBED_CALL(problems_message, ProblemsCtx, .report = file.report, .item = &item, .out = s_message,
                           .capacity = EMBED_SIZEOF(s_message));
            *args->row = (ProblemRow){0,      s_path,         "",           0ULL, 0u, 0, item.severity, s_message,
                                      length, item.from_line, item.from_col};
            return 1;
        }
        first += 1u + under;
    }
    return 0;
}

// One servers_problems_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const ServersProblemsCfg *args;
    int out;
} ProblemsRowJob;

static void problems_row_job(void *context)
{
    ProblemsRowJob *const job = context;
    job->out = problems_row_run(job->args);
}

int servers_problems_row(const ServersProblemsCfg *args)
{
    ProblemsRowJob job = {args, 0};
    job_ring_run(&s_problems_jobs, problems_row_job, &job);
    return job.out;
}

// the span `at` of the file at `path` read into `span`, in a job
static int problems_span_run(const ServersProblemsCfg *args)
{
    for (unsigned int place = 0u; (args->path != EMBED_NULL) && (place < s_problems.count); place += 1u)
    {
        const CarcerMovableEntry *const report = EMBED_CALL(problems_file_at, ProblemsCtx, .at = place).report;
        if (EMBED_CALL(problems_report_is, ProblemsCtx, .report = report, .path = args->path))
        {
            ServerReportHead head = {0};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = report, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
            if (args->at >= head.count)
            {
                return 0;
            }
            ServerStoredDiagnostic item = {0};
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = report, .offset = SERVER_REPORT_ITEM_AT(args->at), .dst = &item, .bytes = EMBED_SIZEOF(item)});
            *args->span = (ProblemSpan){item.severity, item.from_line, item.from_col, item.to_line, item.to_col};
            return 1;
        }
    }
    return 0;
}

// One servers_problems_span as a job: what the caller asks, and what the job gives back
typedef struct
{
    const ServersProblemsCfg *args;
    int out;
} ProblemsSpanJob;

static void problems_span_job(void *context)
{
    ProblemsSpanJob *const job = context;
    job->out = problems_span_run(job->args);
}

int servers_problems_span(const ServersProblemsCfg *args)
{
    ProblemsSpanJob job = {args, 0};
    job_ring_run(&s_problems_jobs, problems_span_job, &job);
    return job.out;
}

// a press on the row `at`, in a job
static int problems_press_run(const ServersProblemsCfg *args)
{
    unsigned int first = 0u;
    for (unsigned int place = 0u; place < s_problems.count; place += 1u)
    {
        ServersProblemFile file = EMBED_CALL(problems_file_at, ProblemsCtx, .at = place);
        if (args->at == first)
        {
            file.closed = !file.closed;
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_problems.table,
                                                                          .offset = CLI_PROBLEMS_FILE_AT(place),
                                                                          .src = &file,
                                                                          .bytes = EMBED_SIZEOF(file)});
            return 0;
        }
        ServerReportHead head = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = file.report, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
        first += 1u + (file.closed ? 0u : head.count);
    }
    return problems_row_run(&(ServersProblemsCfg){.at = args->at, .row = args->row}) && !args->row->is_file;
}

// One servers_problems_press as a job: what the caller asks, and what the job gives back
typedef struct
{
    const ServersProblemsCfg *args;
    int out;
} ProblemsPressJob;

static void problems_press_job(void *context)
{
    ProblemsPressJob *const job = context;
    job->out = problems_press_run(job->args);
}

int servers_problems_press(const ServersProblemsCfg *args)
{
    ProblemsPressJob job = {args, 0};
    job_ring_run(&s_problems_jobs, problems_press_job, &job);
    return job.out;
}

// the tree's check run over every file of the tree, the problems pane its sink, with the check's args the context
static void problems_files_checked(const FilesEachCfg *view)
{
    const ServersProblemsCfg *const args = view->context;
    const Picked *const files = view->files;
    // The paths read out of the view into one cell of this call, with the list of them first. A first pass counts the
    // paths' bytes and their ends
    unsigned long long text_bytes = 0ULL;
    for (unsigned int at = 0u; at < files->count; at += 1u)
    {
        char path[PATH_MAX_LEN];
        (void)EMBED_CALL(cli_files_view_read.at, FilesViewCfg, .view = files, .index = at, .path_out = path);
        text_bytes += cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}) + 1ULL;
    }
    const unsigned long long list_bytes = ((unsigned long long)files->count + 1ULL) * EMBED_SIZEOF(const char *);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(list_bytes + text_bytes, g_servers_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    const char **const paths = (const char **)(void *)cell;
    char *const text = (char *)(cell + list_bytes);
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at < files->count; at += 1u)
    {
        (void)EMBED_CALL(cli_files_view_read.at, FilesViewCfg, .view = files, .index = at, .path_out = text + used);
        paths[at] = text + used;
        used += cellul.len(&(CatenaFinitaCfg){.src = text + used, .cap = PATH_MAX_LEN}) + 1ULL;
    }
    const ServersSink sink = servers_problems_sink(&(ServersProblemsCfg){.root = args->root});
    (void)EMBED_CALL(servers_root_sink_count.check_tree, ServersRootSinkCountCfg, .root = args->root, .files = paths,
                     .count = files->count, .sink = &sink);
    g_platform_guard->buf_release(cell, g_servers_owner);
}

void servers_problems_check(const ServersProblemsCfg *args)
{
    if (servers_problems_checking())
    {
        servers_stop_check();
        return;
    }
    if (args->root == EMBED_NULL)
    {
        return;
    }
    ServersProblemsCfg checked = *args;
    (void)EMBED_CALL(cli_files_root_paths.each, FilesRootPathsCfg, .root = args->root, .each = problems_files_checked,
                     .context = &checked);
}
