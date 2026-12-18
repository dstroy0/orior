// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job_runs.c: the store of the Run pane (job_runs.h). The catalog by group, the chosen job, the runs that the pane
// starts and stops, and the sink of their threads. A report is a movable cell of its record and its text.
//
// The thread of a run pushes the token of a report on the ticket ring, under a ticket of its own. It waits where the
// ring is a lap behind, and wakes the view's thread.
//
// The step pops the reports in ticket order on the view's thread,
// into the runs. The start of a run is a record. A line goes once through the xterm, as its plain text and its spans,
// into the three rings of the run. The oldest lines go as a new one needs the room. An end is a state, and the oldest
// ended runs past CLI_JOB_RUNS_RETAINED go with their cells
#include "../../../../includes/runner/job_runs_internal.h"

#include "../../../../includes/command_line/command_line_internal.h"
#include "../../../../includes/messages/messages.h"
#include "embed_atomic.h"

// the sentence that refuses a start with no chosen job
#define JOB_RUNS_NONE_CHOSEN cli_message("job-runs.no-job-chosen")

CliJobRunsStore g_cli_job_runs_store = {.chosen = CLI_CATALOG_NONE, .focus = CLI_JOB_RUNS_FILTER};

// A report on its way: its type, its run, the stream of its line, and its text after the record in its movable
// cell. For an end, its code where it has one, and whether a stop ended the run
typedef struct
{
    unsigned int type;
    unsigned int stream;
    unsigned long long run;
    unsigned long long length;
    long long code;
    int has_code;
    int stopped;
} JobRunsReport;

// A group as it stood before the next read of the catalog: its name and whether it stood open
typedef struct
{
    char name[CLI_NAME_MAX_LEN];
    int open;
} JobRunsGroupWas;

// The ticket ring of the reports, over the part of the reports in the block of rings, as the pane begins. Its
// turnstiles, zeros at rest. The next ticket of the thread of a run, and the next pop of the view's thread, which that
// thread alone touches. The wake of the thread of a run while each place of the ring is in flight. The wake of the
// view's thread
static EmbedTicketRing s_reports = {.mask = (1u << CLI_JOB_RUNS_REPORTS_SHIFT) - 1u};
static EmbedTurnstiles s_turnstiles;
static embed_atomic_u32 s_ticket;
static embed_u32 s_taken;
static CliWake s_room = CLI_WAKE_INIT;
static void (*s_woken)(void);

typedef struct
{
    const JobRunsReport *report;
    const char *text;
    unsigned int at;
    unsigned long long run;
    CliJobRunsRun *copy;
    CliJobRunsRings *rings;
    JobRunsReport *popped;
} JobRunsCtx;

int cli_job_runs_group_write(const CliJobRunsCellCfg *args)
{
    const CarcerMovableEntry **const cell = &g_cli_job_runs_store.group[args->at];
    *cell = (*cell != NULL) ? *cell : g_platform_guard->movable_buf_alloc(sizeof(*args->group), g_cli_job_runs_owner);
    return (*cell != NULL) && g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                                  .cell = *cell, .offset = 0ULL, .src = args->group, .bytes = sizeof(*args->group)});
}

int cli_job_runs_run_write(const CliJobRunsCellCfg *args)
{
    const CarcerMovableEntry **const cell = &g_cli_job_runs_store.run[args->at];
    *cell = (*cell != NULL) ? *cell : g_platform_guard->movable_buf_alloc(sizeof(*args->run), g_cli_job_runs_owner);
    return (*cell != NULL) && g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                                  .cell = *cell, .offset = 0ULL, .src = args->run, .bytes = sizeof(*args->run)});
}

int cli_job_runs_section_write(const CliJobRunsCellCfg *args)
{
    const CarcerMovableEntry **const cell = &g_cli_job_runs_store.section[args->at];
    *cell = (*cell != NULL) ? *cell : g_platform_guard->movable_buf_alloc(sizeof(*args->section), g_cli_job_runs_owner);
    return (*cell != NULL) &&
           g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
               .cell = *cell, .offset = 0ULL, .src = args->section, .bytes = sizeof(*args->section)});
}

// every group's cell given back, the groups none
EMBED_INLINE void groups_released(const JobRunsCtx *args)
{
    (void)args;
    CliJobRunsStore *const store = &g_cli_job_runs_store;
    for (unsigned int at = 0u; at < store->groups; at += 1u)
    {
        (void)g_platform_guard->movable_buf_release(store->group[at], g_cli_job_runs_owner);
        store->group[at] = NULL;
    }
    store->groups = 0u;
}

// the place of the run numbered `run` among the store's runs, `runs` where none is: each record's number read alone
EMBED_INLINE unsigned int run_place(const JobRunsCtx *args)
{
    const CliJobRunsStore *const store = &g_cli_job_runs_store;
    for (unsigned int at = store->runs; at > 0u; at -= 1u)
    {
        unsigned long long number = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = store->run[at - 1u],
                                                                     .offset = offsetof(CliJobRunsRun, run),
                                                                     .dst = &number,
                                                                     .bytes = sizeof(number)});
        if (number == args->run)
        {
            return at - 1u;
        }
    }
    return store->runs;
}

// the copy's state written anew from what the run reports: `#n running`, `#n stopped`, `#n exit N` or `#n ended`,
// the place of the word after the number located beside it
EMBED_INLINE void state_written(const JobRunsCtx *args)
{
    CliJobRunsRun *const run = args->copy;
    VerbaLinea line = {run->state, sizeof(run->state), 0ULL};
    mmgr_line_ch(&line, '#');
    mmgr_line_decimal(&line, run->run, 1u);
    mmgr_line_ch(&line, ' ');
    // the state's bytes are fewer than its array's, far inside an unsigned int
    run->word_at = (unsigned int)line.at;
    if (run->live)
    {
        mmgr_line_put(&line, "running");
    }
    else if (run->stopped)
    {
        mmgr_line_put(&line, "stopped");
    }
    else if (run->has_code)
    {
        mmgr_line_put(&line, "exit ");
        mmgr_line_put(&line, (run->code < 0LL) ? "-" : "");
        // the code's magnitude is a long long's, read as unsigned
        mmgr_line_decimal(&line, (unsigned long long)((run->code < 0LL) ? -run->code : run->code), 1u);
    }
    else
    {
        mmgr_line_put(&line, "ended");
    }
    // the state's bytes are fewer than its array's
    run->state_length = mmgr_line_ok(&line) ? (unsigned int)line.at : 0u;
}

// the copy's cells let go: its id, and its set of rings made free where it took one
EMBED_INLINE void run_cells_released(const JobRunsCtx *args)
{
    (void)g_platform_guard->movable_buf_release(args->copy->job_id, g_cli_job_runs_owner);
    if (args->copy->rings_taken != NULL)
    {
        *args->copy->rings_taken = 0u;
    }
}

// the run `at` released: its cells let go, its own with them, and each run after it moved up a place. Also the run on
// show, let go where it was this one
EMBED_INLINE void run_released(const JobRunsCtx *args)
{
    CliJobRunsStore *const store = &g_cli_job_runs_store;
    CliJobRunsRun run;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = g_cli_job_runs_store.run[args->at], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
    store->displayed = (store->displayed == run.run) ? 0ULL : store->displayed;
    EMBED_CALL(run_cells_released, JobRunsCtx, .copy = &run);
    (void)g_platform_guard->movable_buf_release(store->run[args->at], g_cli_job_runs_owner);
    for (unsigned int from = args->at + 1u; from < store->runs; from += 1u)
    {
        store->run[from - 1u] = store->run[from];
    }
    store->run[store->runs - 1u] = NULL;
    store->runs -= 1u;
}

// the start of a run. At the max of runs, the oldest ended run goes, and the call drops the start where no run ended.
// The record goes after the runs in a cell of its own, and the id of its job with its bytes in another. The call finds
// the job in the catalog, and shows the run where its job is the chosen job
EMBED_INLINE void start_read(const JobRunsCtx *args)
{
    CliJobRunsStore *const store = &g_cli_job_runs_store;
    if (store->runs == CLI_JOB_RUNS_MAX)
    {
        unsigned int oldest = 0u;
        int live = 1;
        while ((oldest < store->runs) && live)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = store->run[oldest],
                                                                         .offset = offsetof(CliJobRunsRun, live),
                                                                         .dst = &live,
                                                                         .bytes = sizeof(live)});
            oldest += live ? 1u : 0u;
        }
        if (oldest == store->runs)
        {
            return;
        }
        EMBED_CALL(run_released, JobRunsCtx, .at = oldest);
    }
    // the id with its end, cut to the path bound, as the catalog's find reads it
    char id[CLI_PATH_MAX_LEN];
    const unsigned long long length =
        (args->report->length < CLI_PATH_MAX_LEN) ? args->report->length : CLI_PATH_MAX_LEN - 1ULL;
    if (length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = id, .src = args->text, .bytes = length});
    }
    id[length] = '\0';
    CliJobRunsRun run = {0};
    run.run = args->report->run;
    run.live = 1;
    run.job_id = g_platform_guard->movable_buf_alloc(length + 1ULL, g_cli_job_runs_owner);
    run.job_id_length = length;
    // the rings lie over the part of the pane in the block of rings, one set for each run of the pane. This run takes
    // a free set
    static CliJobRunsRings s_rings[CLI_JOB_RUNS_MAX];
    static unsigned char s_rings_taken[CLI_JOB_RUNS_MAX];
    for (unsigned int set = 0u; (run.rings == NULL) && (set < CLI_JOB_RUNS_MAX); set += 1u)
    {
        if (s_rings_taken[set] == 0u)
        {
            s_rings_taken[set] = 1u;
            run.rings = &s_rings[set];
            run.rings_taken = &s_rings_taken[set];
            unsigned char *const span = EMBED_CALL(cli_rings.part, CliRingsPartCfg, .part = CLI_RINGS_JOB_RUNS) +
                                        ((unsigned long long)set * CLI_JOB_RUNS_SET_BYTES);
            run.rings->text_bytes = span + CLI_JOB_RUNS_SET_TEXT_AT;
            run.rings->line_bytes = (CliJobRunsLine *)(void *)(span + CLI_JOB_RUNS_SET_LINE_AT);
            run.rings->span_bytes = (CliTerminalXtermSpan *)(void *)(span + CLI_JOB_RUNS_SET_SPAN_AT);
        }
    }
    if ((run.job_id == NULL) || (run.rings == NULL))
    {
        EMBED_CALL(run_cells_released, JobRunsCtx, .copy = &run);
        return;
    }
    CliJobRunsRings *const rings = run.rings;
    rings->text_put = 0u;
    rings->text_taken = 0u;
    (void)anularis.init(&(AnularisCfg){
        .ring = &rings->text, .buf = rings->text_bytes, .capacity = CLI_JOB_RUNS_TEXT_MAX, .segment_count = 1u});
    (void)anularis.init(&(AnularisCfg){.ring = &rings->line,
                                       .buf = (embed_u8 *)(void *)rings->line_bytes,
                                       .capacity = (unsigned long long)CLI_LINES_MAX * sizeof(CliJobRunsLine),
                                       .segment_count = CLI_LINES_MAX,
                                       .segment_bytes = sizeof(CliJobRunsLine)});
    (void)anularis.init(
        &(AnularisCfg){.ring = &rings->span,
                       .buf = (embed_u8 *)(void *)rings->span_bytes,
                       .capacity = (unsigned long long)CLI_JOB_RUNS_SPANS_MAX * sizeof(CliTerminalXtermSpan),
                       .segment_count = CLI_JOB_RUNS_SPANS_MAX,
                       .segment_bytes = sizeof(CliTerminalXtermSpan)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = run.job_id, .offset = 0ULL, .src = id, .bytes = length + 1ULL});
    run.job = (store->catalog != NULL)
                  ? EMBED_CALL(cli_catalog_id.find, CliCatalogIdCfg, .catalog_read = store->catalog, .id = id)
                  : CLI_CATALOG_NONE;
    EMBED_CALL(state_written, JobRunsCtx, .copy = &run);
    (void)EMBED_CALL(cli_job_runs_cells.run_write, CliJobRunsCellCfg, .at = store->runs, .run = &run);
    store->runs += 1u;
    store->displayed = ((run.job != CLI_CATALOG_NONE) && (run.job == store->chosen)) ? run.run : store->displayed;
}

// the rings' oldest line released: its bytes consumed from the text ring, its spans' segments and its record's
// released
EMBED_INLINE void oldest_released(const JobRunsCtx *args)
{
    CliJobRunsRings *const rings = args->rings;
    size_t front = 0u;
    if (!anularis.seg_front(&(AnularisCfg){.ring = &rings->line, .out_index = &front}))
    {
        return;
    }
    // a segment of the line ring is one line record, positioned at the record's alignment
    const CliJobRunsLine *const line =
        (const CliJobRunsLine *)(const void *)anularis.seg_at(&(AnularisCfg){.ring = &rings->line, .index = front});
    anularis.consume(&(AnularisCfg){.ring = &rings->text, .bytes = line->length});
    rings->text_taken += line->length;
    for (unsigned int at = 0u; at < line->spans; at += 1u)
    {
        anularis.seg_release(&(AnularisCfg){.ring = &rings->span});
    }
    anularis.seg_release(&(AnularisCfg){.ring = &rings->line});
}

// a line of the run `at`. Its text, cut to CLI_JOB_RUNS_LINE_MAX bytes, goes through the xterm into its plain bytes and
// its spans. The oldest lines of the run go until the rings have the room. The plain bytes go in the text ring. Each
// span goes as a segment of the spans ring, and the record of the line to the line ring
EMBED_INLINE void line_read(const JobRunsCtx *args)
{
    CliJobRunsRun run;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = g_cli_job_runs_store.run[args->at], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
    CliJobRunsRings *const rings = run.rings;
    const unsigned long long size =
        (args->report->length < CLI_JOB_RUNS_LINE_MAX) ? args->report->length : CLI_JOB_RUNS_LINE_MAX;
    char plain[CLI_JOB_RUNS_LINE_MAX];
    CliTerminalXtermSpan spans[CLI_JOB_RUNS_LINE_SPANS];
    unsigned long long plain_size = 0ULL;
    const unsigned int count =
        EMBED_CALL(cli_terminal_xterm_spans_table.spans, CliTerminalXtermSpansCfg, .text = args->text, .size = size,
                   .plain_out = plain, .plain_capacity = sizeof(plain), .plain_size_out = &plain_size,
                   .spans_out = spans, .spans_capacity = CLI_JOB_RUNS_LINE_SPANS);
    while ((anularis.seg_inflight(&(AnularisCfg){.ring = &rings->line}) != 0u) &&
           ((anularis.seg_inflight(&(AnularisCfg){.ring = &rings->line}) == CLI_LINES_MAX) ||
            (anularis.vacant(&(AnularisCfg){.ring = &rings->text}) < plain_size) ||
            (anularis.seg_inflight(&(AnularisCfg){.ring = &rings->span}) + count > CLI_JOB_RUNS_SPANS_MAX)))
    {
        EMBED_CALL(oldest_released, JobRunsCtx, .rings = rings);
    }
    const unsigned int start = rings->text_put;
    (void)anularis.put(
        &(AnularisCfg){.ring = &rings->text, .src = (const embed_u8 *)(const void *)plain, .bytes = plain_size});
    // the plain bytes are at max the line bound, inside an unsigned int
    rings->text_put += (unsigned int)plain_size;
    size_t span_first = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        size_t segment = 0u;
        (void)anularis.seg_next(&(AnularisCfg){.ring = &rings->span, .out_index = &segment});
        span_first = (at == 0u) ? segment : span_first;
        memor.cpy(&(MemoriaCfg){.dst = anularis.seg_at(&(AnularisCfg){.ring = &rings->span, .index = segment}),
                                .src = &spans[at],
                                .bytes = sizeof(spans[0])});
        anularis.seg_publish(&(AnularisCfg){.ring = &rings->span});
    }
    size_t segment = 0u;
    (void)anularis.seg_next(&(AnularisCfg){.ring = &rings->line, .out_index = &segment});
    // the span's segment is inside the spans ring's count, an unsigned int
    const CliJobRunsLine line = {start, (unsigned int)plain_size, args->report->stream, (unsigned int)span_first,
                                 count};
    memor.cpy(&(MemoriaCfg){.dst = anularis.seg_at(&(AnularisCfg){.ring = &rings->line, .index = segment}),
                            .src = &line,
                            .bytes = sizeof(line)});
    anularis.seg_publish(&(AnularisCfg){.ring = &rings->line});
}

// the ended runs of the job of the run `at` past CLI_JOB_RUNS_RETAINED, released, the oldest first. The call never
// releases a run that still goes; it releases the run that ended
EMBED_INLINE void runs_retained(const JobRunsCtx *args)
{
    const CliJobRunsStore *const store = &g_cli_job_runs_store;
    CliJobRunsRun ended_run;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = g_cli_job_runs_store.run[args->at], .offset = 0ULL, .dst = &ended_run, .bytes = sizeof(ended_run)});
    char job_id[CLI_PATH_MAX_LEN];
    const unsigned long long job_id_length =
        (ended_run.job_id_length < CLI_PATH_MAX_LEN) ? ended_run.job_id_length : CLI_PATH_MAX_LEN - 1ULL;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = ended_run.job_id, .offset = 0ULL, .dst = job_id, .bytes = job_id_length});
    job_id[job_id_length] = '\0';
    char other_id[CLI_PATH_MAX_LEN];
    unsigned int ended = 0u;
    for (unsigned int at = 0u; at < store->runs; at += 1u)
    {
        CliJobRunsRun one;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_job_runs_store.run[at], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
        const unsigned long long other_length =
            (one.job_id_length < CLI_PATH_MAX_LEN) ? one.job_id_length : CLI_PATH_MAX_LEN - 1ULL;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one.job_id, .offset = 0ULL, .dst = other_id, .bytes = other_length});
        other_id[other_length] = '\0';
        ended += (!one.live && cellul.eq(&(CatenaFinitaCfg){.src = other_id, .other = job_id, .cap = CLI_PATH_MAX_LEN}))
                     ? 1u
                     : 0u;
    }
    for (unsigned int at = 0u; (ended > CLI_JOB_RUNS_RETAINED) && (at < store->runs);)
    {
        CliJobRunsRun one;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_job_runs_store.run[at], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
        const unsigned long long other_length =
            (one.job_id_length < CLI_PATH_MAX_LEN) ? one.job_id_length : CLI_PATH_MAX_LEN - 1ULL;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one.job_id, .offset = 0ULL, .dst = other_id, .bytes = other_length});
        other_id[other_length] = '\0';
        if (!one.live && (one.run != ended_run.run) &&
            cellul.eq(&(CatenaFinitaCfg){.src = other_id, .other = job_id, .cap = CLI_PATH_MAX_LEN}))
        {
            EMBED_CALL(run_released, JobRunsCtx, .at = at);
            ended -= 1u;
            continue;
        }
        at += 1u;
    }
}

// the end of a run: its state, its code where it has one, and whether a stop ended it. The job keeps its ended runs
EMBED_INLINE void end_read(const JobRunsCtx *args)
{
    CliJobRunsRun run;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = g_cli_job_runs_store.run[args->at], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
    run.live = 0;
    run.stopped = args->report->stopped;
    run.has_code = args->report->has_code;
    run.code = args->report->code;
    EMBED_CALL(state_written, JobRunsCtx, .copy = &run);
    (void)EMBED_CALL(cli_job_runs_cells.run_write, CliJobRunsCellCfg, .at = args->at, .run = &run);
    EMBED_CALL(runs_retained, JobRunsCtx, .at = args->at);
}

void cli_job_runs_begin(const CliJobRunsWokenCfg *args)
{
    s_woken = args->woken;
    // the ring of reports over its places in the block of rings, before the thread of any run reports
    s_reports.slots =
        (EmbedTicketRingSlot *)(void *)EMBED_CALL(cli_rings.part, CliRingsPartCfg, .part = CLI_RINGS_JOB_RUNS_REPORTS);
    // the store's own catalog cell taken as the window starts and retained until it ends, the tree's jobs read into it
    // again on each refresh
    if (g_cli_job_runs_store.own.job == NULL)
    {
        EMBED_CALL(cli_catalog_cells.take, CliCatalogCellsCfg, .catalog = &g_cli_job_runs_store.own,
                   .cells = g_cli_job_runs_owner, .jobs_max = CLI_LINE_JOBS);
    }
}

// what a run of the pane reports on its own thread, as a report of the store. Its type and its stream come from the
// words of the runner
static void job_runs_emit(const CliEachEventCfg *args)
{
    const CliRunEvent *const event = args->event;
    const int stderr_stream =
        (event->stream != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = event->stream, .other = "stderr", .cap = 8ULL});
    const int command_stream =
        (event->stream != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = event->stream, .other = "command", .cap = 8ULL});
    EMBED_CALL(cli_job_runs_report.store, CliJobRunsReportCfg,
               .type = (event->type == CLI_RUN_EVENT_START)  ? CLI_JOB_RUNS_STARTED
                       : (event->type == CLI_RUN_EVENT_LINE) ? CLI_JOB_RUNS_LINE
                                                             : CLI_JOB_RUNS_ENDED,
               .run = event->run, .job = event->job,
               .stream =
                   stderr_stream ? CLI_JOB_RUN_STDERR : (command_stream ? CLI_JOB_RUN_COMMAND : CLI_JOB_RUN_STDOUT),
               .text = event->text, .has_code = event->has_code, .code = event->code, .stopped = event->stopped);
}

const CliRunSink cli_job_runs_sink = {job_runs_emit, NULL};

void cli_job_runs_reported(const CliJobRunsReportCfg *args)
{
    const char *const text = (args->type == CLI_JOB_RUNS_STARTED) ? args->job
                             : (args->type == CLI_JOB_RUNS_LINE)  ? args->text
                                                                  : NULL;
    const unsigned long long length =
        (text != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_LINES_TEXT}) : 0ULL;
    const JobRunsReport report = {args->type, args->stream,   args->run,    length,
                                  args->code, args->has_code, args->stopped};
    // the report in a movable cell of its own, its text after its record. The call drops a report with no room
    const CarcerMovableEntry *const cell =
        (s_reports.slots != NULL) ? g_platform_guard->movable_buf_alloc(sizeof(report) + length, g_cli_job_runs_owner)
                                  : NULL;
    if (cell == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &report, .bytes = sizeof(report)});
    if (length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = sizeof(report), .src = text, .bytes = length});
    }
    // a ticket, a wait for its place where the ring is a lap behind, and the token of the cell under it. The view's
    // thread pops in ticket order
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_room);
        if (ticket_order_room(&s_reports, ticket))
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_room, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the token of the cell as the entry of the pass, and as the word in its place of the ring
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)cell;
    embed_u64 seen_word = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_turnstiles, address, &s_reports,
                     stamp, &seen_word);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_turnstiles, address, &s_reports, stamp,
                     (void *)(embed_word)cell, &seen_word);
    if (s_woken != NULL)
    {
        s_woken();
    }
}

// the next report off the ring, in `report`, and its text in a cell of the temporary tier with its end. The cell of
// the text, or NULL where no report waits or the text has no room. Either way the report's own cell and its place go
// back once the call has it
EMBED_INLINE char *report_popped(const JobRunsCtx *args)
{
    JobRunsReport *const report = args->popped;
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_reports, s_taken, &stamp))
    {
        return NULL;
    }
    // Explicit cast carries the pop's place as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&s_taken;
    void *popped = NULL;
    embed_u64 seen_word = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_turnstiles, address, &s_reports, stamp,
                     &popped, &seen_word);
    const CarcerMovableEntry *const cell = popped;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = report, .bytes = sizeof(*report)});
    char *const text = g_platform_guard->temporary_buf_alloc(report->length + 1ULL, g_cli_job_runs_owner);
    if (text != NULL)
    {
        if (report->length != 0ULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = cell, .offset = sizeof(*report), .dst = text, .bytes = report->length});
        }
        text[report->length] = '\0';
    }
    (void)g_platform_guard->movable_buf_release(cell, g_cli_job_runs_owner);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_turnstiles, &s_reports, stamp,
                     &seen_word);
    s_taken += 1u;
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_room);
    return text;
}

int cli_job_runs_step(const CliJobRunsWokenCfg *args)
{
    (void)args;
    int read = 0;
    for (;;)
    {
        JobRunsReport report;
        char *const text = EMBED_CALL(report_popped, JobRunsCtx, .popped = &report);
        if (text == NULL)
        {
            break;
        }
        read = 1;
        if (report.type == CLI_JOB_RUNS_STARTED)
        {
            EMBED_CALL(start_read, JobRunsCtx, .report = &report, .text = text);
        }
        else
        {
            const unsigned int place = EMBED_CALL(run_place, JobRunsCtx, .run = report.run);
            if (place != g_cli_job_runs_store.runs)
            {
                if (report.type == CLI_JOB_RUNS_LINE)
                {
                    EMBED_CALL(line_read, JobRunsCtx, .report = &report, .text = text, .at = place);
                }
                else
                {
                    EMBED_CALL(end_read, JobRunsCtx, .report = &report, .at = place);
                }
            }
        }
        g_platform_guard->buf_release(text, g_cli_job_runs_owner);
    }
    if (!read)
    {
        return 0;
    }
    EMBED_CALL(cli_job_runs_internal.sections_settle, CliJobRunsCtx, .values = NULL);
    return 1;
}

void cli_job_runs_read(const CliJobRunsRootCfg *args)
{
    CliJobRunsStore *const store = &g_cli_job_runs_store;
    // a copy of the names and open flags of the groups before they go, in a cell of the call's own. The name of a
    // group is the catalog's own text, which goes with it
    const unsigned int was_groups = store->groups;
    JobRunsGroupWas *const was =
        (was_groups != 0u)
            ? g_platform_guard->temporary_buf_alloc(was_groups * sizeof(JobRunsGroupWas), g_cli_job_runs_owner)
            : NULL;
    for (unsigned int old = 0u; (was != NULL) && (old < was_groups); old += 1u)
    {
        CliJobRunsGroup one;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_job_runs_store.group[old], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
        const unsigned long long length =
            cellul.len(&(CatenaFinitaCfg){.src = one.name, .cap = CLI_NAME_MAX_LEN - 1ULL});
        memor.cpy(&(MemoriaCfg){.dst = was[old].name, .src = one.name, .bytes = length});
        was[old].name[length] = '\0';
        was[old].open = one.open;
    }
    EMBED_CALL(groups_released, JobRunsCtx, .at = 0u);
    store->catalog = args->catalog;
    if ((args->catalog == NULL) && (args->root != NULL) && (store->own.job != NULL))
    {
        // the store's own catalog emptied and the tree's jobs read into it again
        EMBED_CALL(cli_catalog_cells.emptied, CliCatalogCellsCfg, .catalog = &store->own);
        EMBED_CALL(cli_catalog_root.read, CliCatalogRootCfg, .root = args->root, .catalog = &store->own);
        store->catalog = &store->own;
    }
    const CliCatalog *const catalog = store->catalog;
    const unsigned int listed = (catalog != NULL) ? catalog->jobs : 0u;
    unsigned int jobs = (listed <= CLI_LINE_JOBS) ? listed : CLI_LINE_JOBS;
    // the jobs' order and their passes, cells of the jobs listed taken anew for this read, none where the cells cannot
    // meet them
    (void)g_platform_guard->movable_buf_release(store->order, g_cli_job_runs_owner);
    (void)g_platform_guard->movable_buf_release(store->passes, g_cli_job_runs_owner);
    store->order = (jobs != 0u) ? g_platform_guard->movable_buf_alloc((unsigned long long)jobs * sizeof(unsigned int),
                                                                      g_cli_job_runs_owner)
                                : NULL;
    store->passes = (jobs != 0u) ? g_platform_guard->movable_buf_alloc(jobs, g_cli_job_runs_owner) : NULL;
    if ((store->order == NULL) || (store->passes == NULL))
    {
        (void)g_platform_guard->movable_buf_release(store->order, g_cli_job_runs_owner);
        (void)g_platform_guard->movable_buf_release(store->passes, g_cli_job_runs_owner);
        store->order = NULL;
        store->passes = NULL;
        jobs = 0u;
    }
    // the groups in the order of their first jobs. Each holds its jobs in the catalog's order after the groups before
    // it, with the open flag of its name
    unsigned int placed = 0u;
    for (unsigned int job = 0u; job < jobs; job += 1u)
    {
        unsigned int group = 0u;
        CliJobRunsGroup one;
        while (group < store->groups)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = g_cli_job_runs_store.group[group], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
            if (cellul.eq(
                    &(CatenaFinitaCfg){.src = one.name, .other = catalog->job[job].group, .cap = CLI_NAME_MAX_LEN}))
            {
                break;
            }
            group += 1u;
        }
        if (group < store->groups)
        {
            continue;
        }
        one = (CliJobRunsGroup){.name = catalog->job[job].group, .first = placed};
        for (unsigned int old = 0u; (was != NULL) && (old < was_groups); old += 1u)
        {
            one.open = cellul.eq(&(CatenaFinitaCfg){.src = was[old].name, .other = one.name, .cap = CLI_NAME_MAX_LEN})
                           ? was[old].open
                           : one.open;
        }
        for (unsigned int member = job; member < jobs; member += 1u)
        {
            if (cellul.eq(
                    &(CatenaFinitaCfg){.src = catalog->job[member].group, .other = one.name, .cap = CLI_NAME_MAX_LEN}))
            {
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = store->order,
                                        .offset = (unsigned long long)placed * sizeof(member),
                                        .src = &member,
                                        .bytes = sizeof(member)});
                placed += 1u;
                one.count += 1u;
            }
        }
        (void)EMBED_CALL(cli_job_runs_cells.group_write, CliJobRunsCellCfg, .at = store->groups, .group = &one);
        store->groups += 1u;
    }
    g_platform_guard->buf_release(was, g_cli_job_runs_owner);
    // the job chosen followed by its id, its form located where it is still listed, and each run's job found again
    const unsigned int chosen =
        ((store->chosen_id[0] != '\0') && (catalog != NULL))
            ? EMBED_CALL(cli_catalog_id.find, CliCatalogIdCfg, .catalog_read = catalog, .id = store->chosen_id)
            : CLI_CATALOG_NONE;
    store->chosen_id[0] = (chosen == CLI_CATALOG_NONE) ? '\0' : store->chosen_id[0];
    const int form_is = (chosen != CLI_CATALOG_NONE) && (catalog->job[chosen].params == store->form_params);
    store->chosen = chosen;
    if (!form_is)
    {
        EMBED_CALL(cli_job_runs_internal.form_clear, CliJobRunsCtx, .values = NULL);
    }
    for (unsigned int at = 0u; at < store->runs; at += 1u)
    {
        CliJobRunsRun run;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_job_runs_store.run[at], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
        char id[CLI_PATH_MAX_LEN];
        const unsigned long long id_length =
            (run.job_id_length < CLI_PATH_MAX_LEN) ? run.job_id_length : CLI_PATH_MAX_LEN - 1ULL;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = run.job_id, .offset = 0ULL, .dst = id, .bytes = id_length});
        id[id_length] = '\0';
        run.job = (catalog != NULL)
                      ? EMBED_CALL(cli_catalog_id.find, CliCatalogIdCfg, .catalog_read = catalog, .id = id)
                      : CLI_CATALOG_NONE;
        (void)EMBED_CALL(cli_job_runs_cells.run_write, CliJobRunsCellCfg, .at = at, .run = &run);
    }
    EMBED_CALL(cli_job_runs_internal.filter_apply, CliJobRunsCtx, .values = NULL);
}

int cli_job_runs_start(const CliJobRunsRunCfg *args)
{
    CliJobRunsStore *const store = &g_cli_job_runs_store;
    store->refusal[0] = '\0';
    store->refusal_length = 0ULL;
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned long long run = 0ULL;
    CliValues *const values = (store->chosen != CLI_CATALOG_NONE)
                                  ? g_platform_guard->temporary_buf_alloc(sizeof(CliValues), g_cli_job_runs_owner)
                                  : NULL;
    if (values != NULL)
    {
        EMBED_CALL(cli_job_runs_internal.values_fill, CliJobRunsCtx, .values = values);
    }
    const int started =
        (values != NULL) && EMBED_CALL(cli_runner_err_msg.runs_start, CliRunnerErrMsgCfg, .err_msg = &err_msg,
                                       .root = args->root, .catalog = store->catalog, .job = store->chosen,
                                       .values = values, .sink = cli_job_runs_sink, .run_number_pointer = &run);
    g_platform_guard->buf_release(values, g_cli_job_runs_owner);
    if (started)
    {
        store->displayed = run;
        return 1;
    }
    // the refusal with its end: the runner's, or why nothing could start
    if (store->chosen == CLI_CATALOG_NONE)
    {
        mmgr_line_put(&err_msg, JOB_RUNS_NONE_CHOSEN);
    }
    const unsigned long long refused = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL;
    if (refused != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = store->refusal, .src = why, .bytes = refused});
    }
    store->refusal[refused] = '\0';
    store->refusal_length = refused;
    return 0;
}

int cli_job_runs_live(const CliJobRunsRunCfg *args)
{
    (void)args;
    const CliJobRunsStore *const store = &g_cli_job_runs_store;
    const unsigned int place = EMBED_CALL(run_place, JobRunsCtx, .run = store->displayed);
    if ((store->displayed == 0ULL) || (place >= store->runs))
    {
        return 0;
    }
    int live = 0;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = store->run[place], .offset = offsetof(CliJobRunsRun, live), .dst = &live, .bytes = sizeof(live)});
    return live;
}

const char *cli_job_runs_chosen(const CliJobRunsRunCfg *args)
{
    (void)args;
    return g_cli_job_runs_store.chosen_id;
}

int cli_job_runs_stop(const CliJobRunsRunCfg *args)
{
    if (!EMBED_CALL(cli_job_runs_run.live, CliJobRunsRunCfg, .root = args->root))
    {
        return 0;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_runner_err_msg_run_number.runs_stop, CliRunnerErrMsgRunNumberCfg, .err_msg = &err_msg,
                      .run_number = g_cli_job_runs_store.displayed);
}

const char *cli_job_runs_refusal(const CliJobRunsRunCfg *args)
{
    *args->length_out = g_cli_job_runs_store.refusal_length;
    return g_cli_job_runs_store.refusal;
}

void cli_job_runs_end(const CliJobRunsWokenCfg *args)
{
    (void)args;
    CliJobRunsStore *const store = &g_cli_job_runs_store;
    // the reports still on the ring read off it and let go, their runs ended before this
    for (;;)
    {
        JobRunsReport report;
        char *const text = EMBED_CALL(report_popped, JobRunsCtx, .popped = &report);
        if (text == NULL)
        {
            break;
        }
        g_platform_guard->buf_release(text, g_cli_job_runs_owner);
    }
    while (store->runs != 0u)
    {
        EMBED_CALL(run_released, JobRunsCtx, .at = store->runs - 1u);
    }
    if (store->own.cells != NULL)
    {
        g_platform_guard->buf_release(store->own.job, store->own.cells);
    }
    EMBED_CALL(groups_released, JobRunsCtx, .at = 0u);
    (void)g_platform_guard->movable_buf_release(store->order, g_cli_job_runs_owner);
    (void)g_platform_guard->movable_buf_release(store->passes, g_cli_job_runs_owner);
    for (unsigned int at = 0u; at < CLI_JOB_RUNS_SECTIONS_MAX; at += 1u)
    {
        (void)g_platform_guard->movable_buf_release(store->section[at], g_cli_job_runs_owner);
    }
    (void)g_platform_guard->movable_buf_release(store->form, g_cli_job_runs_owner);
    EMBED_CALL(cli_typed.release, CliTypedCfg, .typed = &store->filter, .owner = g_cli_job_runs_owner);
    *store = (CliJobRunsStore){.chosen = CLI_CATALOG_NONE, .focus = CLI_JOB_RUNS_FILTER};
    s_woken = NULL;
}
