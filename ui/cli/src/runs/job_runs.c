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
// ended runs past JOB_RUNS_RETAINED go with their cells
#include "../../../../includes/runner/job_runs.h"
#include "../../../../includes/command_line/command_line_internal.h"
#include "../../../../includes/command_line/commands.h"
#include "../../../../includes/command_line/rings.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/runner/job_runs_internal.h"
#include "../../../../includes/runner/runner.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"

#include "embed_atomic.h"
#include "embed_ticket_ring.h"
#include "memoria_anularis/memoria_anularis.h"

// a group's, a run's or a section's copy written whole into the cell at `at`, with the cell taken where none is there.
// 1, or 0 where the cells cannot meet it (job_runs.c)
typedef struct
{
    unsigned int at;
    JobRunsGroup *group;
    JobRunsRun *run;
    const JobRunsSection *section;
} JobRunsCellCfg;
static int job_runs_group_write(const JobRunsCellCfg *args);
static int job_runs_run_write(const JobRunsCellCfg *args);
static int job_runs_section_write(const JobRunsCellCfg *args);

typedef struct
{
    int (*group_write)(const JobRunsCellCfg *args);
    int (*run_write)(const JobRunsCellCfg *args);
    int (*section_write)(const JobRunsCellCfg *args);
} JobRunsCellsNs;
EMBED_TABLE_LAYOUT(JobRunsCellsNs, group_write, run_write, section_write);
EMBED_TABLE_STORAGE JobRunsCellsNs job_runs_cells EMBED_UNUSED = {
    .group_write = job_runs_group_write,
    .run_write = job_runs_run_write,
    .section_write = job_runs_section_write,
};

// the sections and the rows set out anew from the store (job_runs.c)
static void job_runs_sections_settle(const RunnerJobRunsCtx *args);
// the form set out empty for the chosen job, none where none is (job_runs.c)
static void job_runs_form_clear(const RunnerJobRunsCtx *args);
// the byte for each job set anew from the filter, and each group's count of those it lets through
static void job_runs_filter_apply(const RunnerJobRunsCtx *args);
// the values of the form's params into `values`. Each param that the form leaves empty takes its default
static void job_runs_values_fill(const RunnerJobRunsCtx *args);
// the value of the param `param`, copied out of the form's cell into `value_out` of JOB_RUNS_FIELD_MAX bytes with
// its end. The call returns its bytes
static unsigned long long job_runs_form_value(const RunnerJobRunsCtx *args);
// the choice `choice` of the param `param` taken, or let go where the param already had it. A choice of many goes among
// the other taken ones
static void job_runs_choice_take(const RunnerJobRunsCtx *args);

typedef struct
{
    void (*sections_settle)(const RunnerJobRunsCtx *args);
    void (*form_clear)(const RunnerJobRunsCtx *args);
    void (*filter_apply)(const RunnerJobRunsCtx *args);
    void (*values_fill)(const RunnerJobRunsCtx *args);
    unsigned long long (*form_value)(const RunnerJobRunsCtx *args);
    void (*choice_take)(const RunnerJobRunsCtx *args);
} JobRunsInternalNs;
EMBED_TABLE_LAYOUT(JobRunsInternalNs, sections_settle, form_clear, filter_apply, values_fill, form_value, choice_take);
EMBED_TABLE_STORAGE JobRunsInternalNs job_runs_internal EMBED_UNUSED = {
    .sections_settle = job_runs_sections_settle,
    .form_clear = job_runs_form_clear,
    .filter_apply = job_runs_filter_apply,
    .values_fill = job_runs_values_fill,
    .form_value = job_runs_form_value,
    .choice_take = job_runs_choice_take,
};

// the one store, read and written on the view's thread alone (job_runs.c)
static JobRunsStore s_job_runs_store = {.chosen = CATALOG_NONE, .focus = JOB_RUNS_FILTER};

// each event of a run stored as a report
static void job_runs_emit(const EachEventCfg *args);

// the sink that a run the pane starts reports to. Its emit stores each event as a report from the run's thread
// (job_runs.c)
static const RunSink job_runs_sink = {job_runs_emit, NULL};

// the sentence that refuses a start with no chosen job
#define JOB_RUNS_NONE_CHOSEN command_line_message("job-runs.no-job-chosen")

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
    char name[NAME_MAX_LEN];
    int open;
} JobRunsGroupWas;

// The ticket ring of the reports, over the part of the reports in the block of rings, as the pane begins. Its
// turnstiles, zeros at rest. The next ticket of the thread of a run, and the next pop of the view's thread, which that
// thread alone touches. The wake of the thread of a run while each place of the ring is in flight. The wake of the
// view's thread
static EmbedTicketRing s_reports = {.mask = (1u << JOB_RUNS_REPORTS_SHIFT) - 1u};
static EmbedTurnstiles s_turnstiles;
static embed_atomic_u32 s_ticket;
static embed_u32 s_taken;
static Wake s_room = WAKE_INIT;
static void (*s_woken)(void);

typedef struct
{
    const JobRunsReport *report;
    const char *text;
    unsigned int at;
    unsigned long long run;
    JobRunsRun *copy;
    JobRunsRings *rings;
    JobRunsReport *popped;
} JobRunsCtx;

static int job_runs_group_write(const JobRunsCellCfg *args)
{
    const CarcerMovableEntry **const cell = &s_job_runs_store.group[args->at];
    *cell = (*cell != NULL) ? *cell : g_platform_guard->movable_buf_alloc(sizeof(*args->group), g_job_runs_owner);
    return (*cell != NULL) && g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                                  .cell = *cell, .offset = 0ULL, .src = args->group, .bytes = sizeof(*args->group)});
}

static int job_runs_run_write(const JobRunsCellCfg *args)
{
    const CarcerMovableEntry **const cell = &s_job_runs_store.run[args->at];
    *cell = (*cell != NULL) ? *cell : g_platform_guard->movable_buf_alloc(sizeof(*args->run), g_job_runs_owner);
    return (*cell != NULL) && g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                                  .cell = *cell, .offset = 0ULL, .src = args->run, .bytes = sizeof(*args->run)});
}

static int job_runs_section_write(const JobRunsCellCfg *args)
{
    const CarcerMovableEntry **const cell = &s_job_runs_store.section[args->at];
    *cell = (*cell != NULL) ? *cell : g_platform_guard->movable_buf_alloc(sizeof(*args->section), g_job_runs_owner);
    return (*cell != NULL) &&
           g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
               .cell = *cell, .offset = 0ULL, .src = args->section, .bytes = sizeof(*args->section)});
}

// every group's cell given back, the groups none
EMBED_INLINE void groups_released(const JobRunsCtx *args)
{
    (void)args;
    JobRunsStore *const store = &s_job_runs_store;
    for (unsigned int at = 0u; at < store->groups; at += 1u)
    {
        (void)g_platform_guard->movable_buf_release(store->group[at], g_job_runs_owner);
        store->group[at] = NULL;
    }
    store->groups = 0u;
}

// the place of the run numbered `run` among the store's runs, `runs` where none is: each record's number read alone
EMBED_INLINE unsigned int run_place(const JobRunsCtx *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    for (unsigned int at = store->runs; at > 0u; at -= 1u)
    {
        unsigned long long number = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = store->run[at - 1u], .offset = offsetof(JobRunsRun, run), .dst = &number, .bytes = sizeof(number)});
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
    JobRunsRun *const run = args->copy;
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
    (void)g_platform_guard->movable_buf_release(args->copy->job_id, g_job_runs_owner);
    if (args->copy->rings_taken != NULL)
    {
        *args->copy->rings_taken = 0u;
    }
}

// the run `at` released: its cells let go, its own with them, and each run after it moved up a place. Also the run on
// show, let go where it was this one
EMBED_INLINE void run_released(const JobRunsCtx *args)
{
    JobRunsStore *const store = &s_job_runs_store;
    JobRunsRun run;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_job_runs_store.run[args->at], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
    store->displayed = (store->displayed == run.run) ? 0ULL : store->displayed;
    EMBED_CALL(run_cells_released, JobRunsCtx, .copy = &run);
    (void)g_platform_guard->movable_buf_release(store->run[args->at], g_job_runs_owner);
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
    JobRunsStore *const store = &s_job_runs_store;
    if (store->runs == JOB_RUNS_MAX)
    {
        unsigned int oldest = 0u;
        int live = 1;
        while ((oldest < store->runs) && live)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = store->run[oldest], .offset = offsetof(JobRunsRun, live), .dst = &live, .bytes = sizeof(live)});
            oldest += live ? 1u : 0u;
        }
        if (oldest == store->runs)
        {
            return;
        }
        EMBED_CALL(run_released, JobRunsCtx, .at = oldest);
    }
    // the id with its end, cut to the path bound, as the catalog's find reads it
    char id[PATH_MAX_LEN];
    const unsigned long long length =
        (args->report->length < PATH_MAX_LEN) ? args->report->length : PATH_MAX_LEN - 1ULL;
    if (length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = id, .src = args->text, .bytes = length});
    }
    id[length] = '\0';
    JobRunsRun run = {0};
    run.run = args->report->run;
    run.live = 1;
    run.job_id = g_platform_guard->movable_buf_alloc(length + 1ULL, g_job_runs_owner);
    run.job_id_length = length;
    // the rings lie over the part of the pane in the block of rings, one set for each run of the pane. This run takes
    // a free set
    static JobRunsRings s_rings[JOB_RUNS_MAX];
    static unsigned char s_rings_taken[JOB_RUNS_MAX];
    for (unsigned int set = 0u; (run.rings == NULL) && (set < JOB_RUNS_MAX); set += 1u)
    {
        if (s_rings_taken[set] == 0u)
        {
            s_rings_taken[set] = 1u;
            run.rings = &s_rings[set];
            run.rings_taken = &s_rings_taken[set];
            unsigned char *const span = EMBED_CALL(command_line_rings.part, RingsPartCfg, .part = RINGS_JOB_RUNS) +
                                        ((unsigned long long)set * JOB_RUNS_SET_BYTES);
            run.rings->text_bytes = span + JOB_RUNS_SET_TEXT_AT;
            run.rings->line_bytes = (JobRunsLine *)(void *)(span + JOB_RUNS_SET_LINE_AT);
            run.rings->span_bytes = (TerminalXtermSpan *)(void *)(span + JOB_RUNS_SET_SPAN_AT);
        }
    }
    if ((run.job_id == NULL) || (run.rings == NULL))
    {
        EMBED_CALL(run_cells_released, JobRunsCtx, .copy = &run);
        return;
    }
    JobRunsRings *const rings = run.rings;
    rings->text_put = 0u;
    rings->text_taken = 0u;
    (void)anularis.init(&(AnularisCfg){
        .ring = &rings->text, .buf = rings->text_bytes, .capacity = JOB_RUNS_TEXT_MAX, .segment_count = 1u});
    (void)anularis.init(&(AnularisCfg){.ring = &rings->line,
                                       .buf = (embed_u8 *)(void *)rings->line_bytes,
                                       .capacity = (unsigned long long)LINES_MAX * sizeof(JobRunsLine),
                                       .segment_count = LINES_MAX,
                                       .segment_bytes = sizeof(JobRunsLine)});
    (void)anularis.init(&(AnularisCfg){.ring = &rings->span,
                                       .buf = (embed_u8 *)(void *)rings->span_bytes,
                                       .capacity = (unsigned long long)JOB_RUNS_SPANS_MAX * sizeof(TerminalXtermSpan),
                                       .segment_count = JOB_RUNS_SPANS_MAX,
                                       .segment_bytes = sizeof(TerminalXtermSpan)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = run.job_id, .offset = 0ULL, .src = id, .bytes = length + 1ULL});
    run.job = (store->catalog != NULL)
                  ? EMBED_CALL(catalog_id.find, CatalogIdCfg, .catalog_read = store->catalog, .id = id)
                  : CATALOG_NONE;
    EMBED_CALL(state_written, JobRunsCtx, .copy = &run);
    (void)EMBED_CALL(job_runs_cells.run_write, JobRunsCellCfg, .at = store->runs, .run = &run);
    store->runs += 1u;
    store->displayed = ((run.job != CATALOG_NONE) && (run.job == store->chosen)) ? run.run : store->displayed;
}

// the rings' oldest line released: its bytes consumed from the text ring, its spans' segments and its record's
// released
EMBED_INLINE void oldest_released(const JobRunsCtx *args)
{
    JobRunsRings *const rings = args->rings;
    size_t front = 0u;
    if (!anularis.seg_front(&(AnularisCfg){.ring = &rings->line, .out_index = &front}))
    {
        return;
    }
    // a segment of the line ring is one line record, positioned at the record's alignment
    const JobRunsLine *const line =
        (const JobRunsLine *)(const void *)anularis.seg_at(&(AnularisCfg){.ring = &rings->line, .index = front});
    anularis.consume(&(AnularisCfg){.ring = &rings->text, .bytes = line->length});
    rings->text_taken += line->length;
    for (unsigned int at = 0u; at < line->spans; at += 1u)
    {
        anularis.seg_release(&(AnularisCfg){.ring = &rings->span});
    }
    anularis.seg_release(&(AnularisCfg){.ring = &rings->line});
}

// a line of the run `at`. Its text, cut to JOB_RUNS_LINE_MAX bytes, goes through the xterm into its plain bytes and
// its spans. The oldest lines of the run go until the rings have the room. The plain bytes go in the text ring. Each
// span goes as a segment of the spans ring, and the record of the line to the line ring
EMBED_INLINE void line_read(const JobRunsCtx *args)
{
    JobRunsRun run;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_job_runs_store.run[args->at], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
    JobRunsRings *const rings = run.rings;
    const unsigned long long size =
        (args->report->length < JOB_RUNS_LINE_MAX) ? args->report->length : JOB_RUNS_LINE_MAX;
    char plain[JOB_RUNS_LINE_MAX];
    TerminalXtermSpan spans[JOB_RUNS_LINE_SPANS];
    unsigned long long plain_size = 0ULL;
    const unsigned int count =
        EMBED_CALL(terminal_xterm_spans_table.spans, TerminalXtermSpansCfg, .text = args->text, .size = size,
                   .plain_out = plain, .plain_capacity = sizeof(plain), .plain_size_out = &plain_size,
                   .spans_out = spans, .spans_capacity = JOB_RUNS_LINE_SPANS);
    while ((anularis.seg_inflight(&(AnularisCfg){.ring = &rings->line}) != 0u) &&
           ((anularis.seg_inflight(&(AnularisCfg){.ring = &rings->line}) == LINES_MAX) ||
            (anularis.vacant(&(AnularisCfg){.ring = &rings->text}) < plain_size) ||
            (anularis.seg_inflight(&(AnularisCfg){.ring = &rings->span}) + count > JOB_RUNS_SPANS_MAX)))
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
    const JobRunsLine line = {start, (unsigned int)plain_size, args->report->stream, (unsigned int)span_first, count};
    memor.cpy(&(MemoriaCfg){.dst = anularis.seg_at(&(AnularisCfg){.ring = &rings->line, .index = segment}),
                            .src = &line,
                            .bytes = sizeof(line)});
    anularis.seg_publish(&(AnularisCfg){.ring = &rings->line});
}

// the ended runs of the job of the run `at` past JOB_RUNS_RETAINED, released, the oldest first. The call never
// releases a run that still goes; it releases the run that ended
EMBED_INLINE void runs_retained(const JobRunsCtx *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    JobRunsRun ended_run;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_job_runs_store.run[args->at], .offset = 0ULL, .dst = &ended_run, .bytes = sizeof(ended_run)});
    char job_id[PATH_MAX_LEN];
    const unsigned long long job_id_length =
        (ended_run.job_id_length < PATH_MAX_LEN) ? ended_run.job_id_length : PATH_MAX_LEN - 1ULL;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = ended_run.job_id, .offset = 0ULL, .dst = job_id, .bytes = job_id_length});
    job_id[job_id_length] = '\0';
    char other_id[PATH_MAX_LEN];
    unsigned int ended = 0u;
    for (unsigned int at = 0u; at < store->runs; at += 1u)
    {
        JobRunsRun one;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_job_runs_store.run[at], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
        const unsigned long long other_length =
            (one.job_id_length < PATH_MAX_LEN) ? one.job_id_length : PATH_MAX_LEN - 1ULL;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one.job_id, .offset = 0ULL, .dst = other_id, .bytes = other_length});
        other_id[other_length] = '\0';
        ended += (!one.live && cellul.eq(&(CatenaFinitaCfg){.src = other_id, .other = job_id, .cap = PATH_MAX_LEN}))
                     ? 1u
                     : 0u;
    }
    for (unsigned int at = 0u; (ended > JOB_RUNS_RETAINED) && (at < store->runs);)
    {
        JobRunsRun one;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_job_runs_store.run[at], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
        const unsigned long long other_length =
            (one.job_id_length < PATH_MAX_LEN) ? one.job_id_length : PATH_MAX_LEN - 1ULL;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = one.job_id, .offset = 0ULL, .dst = other_id, .bytes = other_length});
        other_id[other_length] = '\0';
        if (!one.live && (one.run != ended_run.run) &&
            cellul.eq(&(CatenaFinitaCfg){.src = other_id, .other = job_id, .cap = PATH_MAX_LEN}))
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
    JobRunsRun run;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_job_runs_store.run[args->at], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
    run.live = 0;
    run.stopped = args->report->stopped;
    run.has_code = args->report->has_code;
    run.code = args->report->code;
    EMBED_CALL(state_written, JobRunsCtx, .copy = &run);
    (void)EMBED_CALL(job_runs_cells.run_write, JobRunsCellCfg, .at = args->at, .run = &run);
    EMBED_CALL(runs_retained, JobRunsCtx, .at = args->at);
}

void job_runs_begin(const JobRunsWokenCfg *args)
{
    s_woken = args->woken;
    // the ring of reports over its places in the block of rings, before the thread of any run reports
    s_reports.slots = (EmbedTicketRingSlot *)(void *)EMBED_CALL(command_line_rings.part, RingsPartCfg,
                                                                .part = RINGS_JOB_RUNS_REPORTS);
    // the store's own catalog cell taken as the window starts and retained until it ends, the tree's jobs read into it
    // again on each refresh
    if (s_job_runs_store.own.job == NULL)
    {
        EMBED_CALL(catalog_cells.take, CatalogCellsCfg, .catalog = &s_job_runs_store.own, .cells = g_job_runs_owner,
                   .jobs_max = LINE_JOBS);
    }
}

// what a run of the pane reports on its own thread, as a report of the store. Its type and its stream come from the
// words of the runner
static void job_runs_emit(const EachEventCfg *args)
{
    const RunEvent *const event = args->event;
    const int stderr_stream =
        (event->stream != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = event->stream, .other = "stderr", .cap = 8ULL});
    const int command_stream =
        (event->stream != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = event->stream, .other = "command", .cap = 8ULL});
    EMBED_CALL(job_runs_report.store, JobRunsReportCfg,
               .type = (event->type == RUN_EVENT_START)  ? JOB_RUNS_STARTED
                       : (event->type == RUN_EVENT_LINE) ? JOB_RUNS_LINE
                                                         : JOB_RUNS_ENDED,
               .run = event->run, .job = event->job,
               .stream = stderr_stream ? JOB_RUN_STDERR : (command_stream ? JOB_RUN_COMMAND : JOB_RUN_STDOUT),
               .text = event->text, .has_code = event->has_code, .code = event->code, .stopped = event->stopped);
}

void job_runs_reported(const JobRunsReportCfg *args)
{
    const char *const text = (args->type == JOB_RUNS_STARTED) ? args->job
                             : (args->type == JOB_RUNS_LINE)  ? args->text
                                                              : NULL;
    const unsigned long long length =
        (text != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = text, .cap = LINES_TEXT}) : 0ULL;
    const JobRunsReport report = {args->type, args->stream,   args->run,    length,
                                  args->code, args->has_code, args->stopped};
    // the report in a movable cell of its own, its text after its record. The call drops a report with no room
    const CarcerMovableEntry *const cell =
        (s_reports.slots != NULL) ? g_platform_guard->movable_buf_alloc(sizeof(report) + length, g_job_runs_owner)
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
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_room);
        if (ticket_order_room(&s_reports, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_room, .seen = seen);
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
    char *const text = g_platform_guard->temporary_buf_alloc(report->length + 1ULL, g_job_runs_owner);
    if (text != NULL)
    {
        if (report->length != 0ULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = cell, .offset = sizeof(*report), .dst = text, .bytes = report->length});
        }
        text[report->length] = '\0';
    }
    (void)g_platform_guard->movable_buf_release(cell, g_job_runs_owner);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_turnstiles, &s_reports, stamp,
                     &seen_word);
    s_taken += 1u;
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_room);
    return text;
}

int job_runs_step(const JobRunsWokenCfg *args)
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
        if (report.type == JOB_RUNS_STARTED)
        {
            EMBED_CALL(start_read, JobRunsCtx, .report = &report, .text = text);
        }
        else
        {
            const unsigned int place = EMBED_CALL(run_place, JobRunsCtx, .run = report.run);
            if (place != s_job_runs_store.runs)
            {
                if (report.type == JOB_RUNS_LINE)
                {
                    EMBED_CALL(line_read, JobRunsCtx, .report = &report, .text = text, .at = place);
                }
                else
                {
                    EMBED_CALL(end_read, JobRunsCtx, .report = &report, .at = place);
                }
            }
        }
        g_platform_guard->buf_release(text, g_job_runs_owner);
    }
    if (!read)
    {
        return 0;
    }
    EMBED_CALL(job_runs_internal.sections_settle, RunnerJobRunsCtx, .values = NULL);
    return 1;
}

void job_runs_read(const JobRunsRootCfg *args)
{
    JobRunsStore *const store = &s_job_runs_store;
    // a copy of the names and open flags of the groups before they go, in a cell of the call's own. The name of a
    // group is the catalog's own text, which goes with it
    const unsigned int was_groups = store->groups;
    JobRunsGroupWas *const was =
        (was_groups != 0u)
            ? g_platform_guard->temporary_buf_alloc(was_groups * sizeof(JobRunsGroupWas), g_job_runs_owner)
            : NULL;
    for (unsigned int old = 0u; (was != NULL) && (old < was_groups); old += 1u)
    {
        JobRunsGroup one;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_job_runs_store.group[old], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = one.name, .cap = NAME_MAX_LEN - 1ULL});
        memor.cpy(&(MemoriaCfg){.dst = was[old].name, .src = one.name, .bytes = length});
        was[old].name[length] = '\0';
        was[old].open = one.open;
    }
    EMBED_CALL(groups_released, JobRunsCtx, .at = 0u);
    store->catalog = args->catalog;
    if ((args->catalog == NULL) && (args->root != NULL) && (store->own.job != NULL))
    {
        // the store's own catalog emptied and the tree's jobs read into it again
        EMBED_CALL(catalog_cells.emptied, CatalogCellsCfg, .catalog = &store->own);
        EMBED_CALL(catalog_root.read, CatalogRootCfg, .root = args->root, .catalog = &store->own);
        store->catalog = &store->own;
    }
    const Catalog *const catalog = store->catalog;
    const unsigned int listed = (catalog != NULL) ? catalog->jobs : 0u;
    unsigned int jobs = (listed <= LINE_JOBS) ? listed : LINE_JOBS;
    // the jobs' order and their passes, cells of the jobs listed taken anew for this read, none where the cells cannot
    // meet them
    (void)g_platform_guard->movable_buf_release(store->order, g_job_runs_owner);
    (void)g_platform_guard->movable_buf_release(store->passes, g_job_runs_owner);
    store->order = (jobs != 0u) ? g_platform_guard->movable_buf_alloc((unsigned long long)jobs * sizeof(unsigned int),
                                                                      g_job_runs_owner)
                                : NULL;
    store->passes = (jobs != 0u) ? g_platform_guard->movable_buf_alloc(jobs, g_job_runs_owner) : NULL;
    if ((store->order == NULL) || (store->passes == NULL))
    {
        (void)g_platform_guard->movable_buf_release(store->order, g_job_runs_owner);
        (void)g_platform_guard->movable_buf_release(store->passes, g_job_runs_owner);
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
        JobRunsGroup one;
        while (group < store->groups)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = s_job_runs_store.group[group], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
            if (cellul.eq(&(CatenaFinitaCfg){.src = one.name, .other = catalog->job[job].group, .cap = NAME_MAX_LEN}))
            {
                break;
            }
            group += 1u;
        }
        if (group < store->groups)
        {
            continue;
        }
        one = (JobRunsGroup){.name = catalog->job[job].group, .first = placed};
        for (unsigned int old = 0u; (was != NULL) && (old < was_groups); old += 1u)
        {
            one.open = cellul.eq(&(CatenaFinitaCfg){.src = was[old].name, .other = one.name, .cap = NAME_MAX_LEN})
                           ? was[old].open
                           : one.open;
        }
        for (unsigned int member = job; member < jobs; member += 1u)
        {
            if (cellul.eq(
                    &(CatenaFinitaCfg){.src = catalog->job[member].group, .other = one.name, .cap = NAME_MAX_LEN}))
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
        (void)EMBED_CALL(job_runs_cells.group_write, JobRunsCellCfg, .at = store->groups, .group = &one);
        store->groups += 1u;
    }
    g_platform_guard->buf_release(was, g_job_runs_owner);
    // the job chosen followed by its id, its form located where it is still listed, and each run's job found again
    const unsigned int chosen =
        ((store->chosen_id[0] != '\0') && (catalog != NULL))
            ? EMBED_CALL(catalog_id.find, CatalogIdCfg, .catalog_read = catalog, .id = store->chosen_id)
            : CATALOG_NONE;
    store->chosen_id[0] = (chosen == CATALOG_NONE) ? '\0' : store->chosen_id[0];
    const int form_is = (chosen != CATALOG_NONE) && (catalog->job[chosen].params == store->form_params);
    store->chosen = chosen;
    if (!form_is)
    {
        EMBED_CALL(job_runs_internal.form_clear, RunnerJobRunsCtx, .values = NULL);
    }
    for (unsigned int at = 0u; at < store->runs; at += 1u)
    {
        JobRunsRun run;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_job_runs_store.run[at], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
        char id[PATH_MAX_LEN];
        const unsigned long long id_length =
            (run.job_id_length < PATH_MAX_LEN) ? run.job_id_length : PATH_MAX_LEN - 1ULL;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = run.job_id, .offset = 0ULL, .dst = id, .bytes = id_length});
        id[id_length] = '\0';
        run.job = (catalog != NULL) ? EMBED_CALL(catalog_id.find, CatalogIdCfg, .catalog_read = catalog, .id = id)
                                    : CATALOG_NONE;
        (void)EMBED_CALL(job_runs_cells.run_write, JobRunsCellCfg, .at = at, .run = &run);
    }
    EMBED_CALL(job_runs_internal.filter_apply, RunnerJobRunsCtx, .values = NULL);
}

int job_runs_start(const JobRunsRunCfg *args)
{
    JobRunsStore *const store = &s_job_runs_store;
    store->refusal[0] = '\0';
    store->refusal_length = 0ULL;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    unsigned long long run = 0ULL;
    Values *const values = (store->chosen != CATALOG_NONE)
                               ? g_platform_guard->temporary_buf_alloc(sizeof(Values), g_job_runs_owner)
                               : NULL;
    if (values != NULL)
    {
        EMBED_CALL(job_runs_internal.values_fill, RunnerJobRunsCtx, .values = values);
    }
    const int started =
        (values != NULL) && EMBED_CALL(runner_err_msg.runs_start, RunnerErrMsgCfg, .err_msg = &err_msg,
                                       .root = args->root, .catalog = store->catalog, .job = store->chosen,
                                       .values = values, .sink = job_runs_sink, .run_number_pointer = &run);
    g_platform_guard->buf_release(values, g_job_runs_owner);
    if (started)
    {
        store->displayed = run;
        return 1;
    }
    // the refusal with its end: the runner's, or why nothing could start
    if (store->chosen == CATALOG_NONE)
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

int job_runs_live(const JobRunsRunCfg *args)
{
    (void)args;
    const JobRunsStore *const store = &s_job_runs_store;
    const unsigned int place = EMBED_CALL(run_place, JobRunsCtx, .run = store->displayed);
    if ((store->displayed == 0ULL) || (place >= store->runs))
    {
        return 0;
    }
    int live = 0;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = store->run[place], .offset = offsetof(JobRunsRun, live), .dst = &live, .bytes = sizeof(live)});
    return live;
}

const char *job_runs_chosen(const JobRunsRunCfg *args)
{
    (void)args;
    return s_job_runs_store.chosen_id;
}

int job_runs_stop(const JobRunsRunCfg *args)
{
    if (!EMBED_CALL(job_runs_run.live, JobRunsRunCfg, .root = args->root))
    {
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(runner_err_msg_run_number.runs_stop, RunnerErrMsgRunNumberCfg, .err_msg = &err_msg,
                      .run_number = s_job_runs_store.displayed);
}

const char *job_runs_refusal(const JobRunsRunCfg *args)
{
    *args->length_out = s_job_runs_store.refusal_length;
    return s_job_runs_store.refusal;
}

void job_runs_end(const JobRunsWokenCfg *args)
{
    (void)args;
    JobRunsStore *const store = &s_job_runs_store;
    // the reports still on the ring read off it and let go, their runs ended before this
    for (;;)
    {
        JobRunsReport report;
        char *const text = EMBED_CALL(report_popped, JobRunsCtx, .popped = &report);
        if (text == NULL)
        {
            break;
        }
        g_platform_guard->buf_release(text, g_job_runs_owner);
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
    (void)g_platform_guard->movable_buf_release(store->order, g_job_runs_owner);
    (void)g_platform_guard->movable_buf_release(store->passes, g_job_runs_owner);
    for (unsigned int at = 0u; at < JOB_RUNS_SECTIONS_MAX; at += 1u)
    {
        (void)g_platform_guard->movable_buf_release(store->section[at], g_job_runs_owner);
    }
    (void)g_platform_guard->movable_buf_release(store->form, g_job_runs_owner);
    EMBED_CALL(text_typed.release, TypedCfg, .typed = &store->filter, .owner = g_job_runs_owner);
    *store = (JobRunsStore){.chosen = CATALOG_NONE, .focus = JOB_RUNS_FILTER};
    s_woken = NULL;
}

// The Run pane's rows (job_runs.h). The rows are in sections, set out in order. Each section holds its
// first row, its rows, their type, the item they read, and the flags of its one row. Each is a cell of the store's, set
// out anew as the store changes, with the cells past those set out given back.
//
// The sections are a group's, a job's, the chosen job's file and about, and a param's. Also the choices of the focused
// param, a run's, and the lines of the displayed run and its end. A binary search over the sections' starts finds a
// row. Its texts point into the catalog, or into the rows' own buffers. Those hold what the call copied out of the
// store's cells for the row last read.

// A choice that the pane shows by a label from the message catalog. The value is what the job stores and the command
// line takes, and the label is the catalog ID of its text
typedef struct
{
    const char *value;
    const char *label;
} RowsChoiceLabel;

// the choices with a label, in the byte order of their values for the binary search. A choice of no entry shows its
// value, as a name that a tool gives does
static const RowsChoiceLabel s_choice_labels[] = {
    {"as Go chooses", "job-runs-rows.choice-go-default"},
    {"build", "job-runs-rows.choice-build"},
    {"files", "job-runs-rows.choice-one-folder"},
    {"one file", "job-runs-rows.choice-one-file"},
    {TRACE_QUIET, "job-runs-rows.choice-quiet"},
    {"run", "job-runs-rows.choice-run"},
    {"run as the system runs it", "job-runs-rows.choice-run-system-path"},
    {"this machine", "job-runs-rows.choice-host"},
    {TRACE_VERBOSE, "job-runs-rows.choice-verbose"},
};

typedef struct
{
    int write;
    unsigned int at;
    unsigned int start;
    unsigned int count;
    unsigned int type;
    unsigned int item;
    unsigned int flags;
    unsigned int row_at;
    unsigned int job;
    const char *text;
    unsigned long long length;
    const char *other;
    unsigned long long other_length;
} RowsCtx;

// the group, the run, the line's text and its spans, and the param's value of the row or line last read. The call
// copies each out of the store's cells, and a reader reads them before the next row
static JobRunsGroup s_row_group;
static JobRunsRun s_row_run;
static char s_row_text[JOB_RUNS_LINE_MAX];
static char s_row_value[JOB_RUNS_FIELD_MAX];
static char s_line_text[JOB_RUNS_LINE_MAX];
static TerminalXtermSpan s_line_spans[JOB_RUNS_LINE_SPANS];

// the section `at` written where the call writes the sections, from the row `start`, with `count` rows of `type` that
// read `item`
EMBED_INLINE void section_put(const RowsCtx *args)
{
    if (args->write && (args->at < JOB_RUNS_SECTIONS_MAX))
    {
        const JobRunsSection section = {args->start, args->count, args->type, args->item, args->flags};
        (void)EMBED_CALL(job_runs_cells.section_write, JobRunsCellCfg, .at = args->at, .section = &section);
    }
}

// whether a run of the job `job` goes
EMBED_INLINE int job_live(const RowsCtx *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    for (unsigned int at = 0u; at < store->runs; at += 1u)
    {
        JobRunsRun run;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_job_runs_store.run[at], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
        if (run.live && (run.job == args->job))
        {
            return 1;
        }
    }
    return 0;
}

// the flags of the run `item`: live, ended with 0, ended otherwise or stopped, and displayed
EMBED_INLINE unsigned int run_flags(const RowsCtx *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    JobRunsRun run;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_job_runs_store.run[args->item], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
    const int failed = !run.live && (run.stopped || (run.has_code && (run.code != 0LL)));
    const int ok = !run.live && !run.stopped && run.has_code && (run.code == 0LL);
    return (run.live ? JOB_RUN_LIVE : 0u) | (ok ? JOB_RUN_OK : 0u) | (failed ? JOB_RUN_FAILED : 0u) |
           ((run.run == store->displayed) ? JOB_RUN_DISPLAYED : 0u);
}

// whether `type` is one of the param types whose choices are the value itself
EMBED_INLINE int type_chosen(const RowsCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = JOB_RUNS_TYPE_CHOICE, .cap = NAME_MAX_LEN}) ||
           cellul.eq(&(CatenaFinitaCfg){.src = args->text, .other = JOB_RUNS_TYPE_MANY, .cap = NAME_MAX_LEN});
}

// the chosen job's sections positioned from `start` from the section `at`, written where `write` is: how many
EMBED_INLINE unsigned int chosen_positioned(const RowsCtx *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    const CatalogJob *const job = &store->catalog->job[args->job];
    unsigned int at = args->at;
    unsigned int row = args->start;
    EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = 1u, .type = JOB_RUN_ABOUT,
               .item = args->job);
    at += 1u;
    row += 1u;
    for (unsigned int param = 0u; param < store->form_params; param += 1u)
    {
        const Param *const one = &store->catalog->param[job->param_first + param];
        const unsigned int flags =
            (one->required ? JOB_RUN_REQUIRED : 0u) | ((param == store->focus) ? JOB_RUN_FOCUSED : 0u);
        EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = 1u,
                   .type = JOB_RUN_PARAM, .item = param, .flags = flags);
        at += 1u;
        row += 1u;
        if ((param == store->focus) && (one->choices != 0u))
        {
            EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = one->choices,
                       .type = JOB_RUN_CHOICE, .item = param);
            at += 1u;
            row += one->choices;
        }
    }
    for (unsigned int run = 0u; run < store->runs; run += 1u)
    {
        JobRunsRun one;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_job_runs_store.run[run], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
        if (one.job != args->job)
        {
            continue;
        }
        EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = 1u, .type = JOB_RUN_RUN,
                   .item = run, .flags = EMBED_CALL(run_flags, RowsCtx, .item = run));
        at += 1u;
        row += 1u;
        if (one.run != store->displayed)
        {
            continue;
        }
        // the lines in flight are at max LINES_MAX, inside an unsigned int
        const unsigned int lines = (unsigned int)anularis.seg_inflight(&(AnularisCfg){.ring = &one.rings->line});
        if (lines != 0u)
        {
            EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = lines,
                       .type = JOB_RUN_LINE, .item = run);
            at += 1u;
            row += lines;
        }
        if (!one.live)
        {
            EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = 1u,
                       .type = JOB_RUN_END, .item = run, .flags = EMBED_CALL(run_flags, RowsCtx, .item = run));
            at += 1u;
        }
    }
    return at - args->at;
}

// every section positioned in order, written into the store's cell where `write` is: how many
EMBED_INLINE unsigned int sections_positioned(const RowsCtx *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    const int filtered = store->filter.length != 0ULL;
    unsigned int at = 0u;
    unsigned int row = 0u;
    for (unsigned int group = 0u; group < store->groups; group += 1u)
    {
        JobRunsGroup one;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_job_runs_store.group[group], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
        if (filtered && (one.listed == 0u))
        {
            continue;
        }
        EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = 1u,
                   .type = JOB_RUN_GROUP, .item = group, .flags = one.open ? JOB_RUN_OPEN : 0u);
        at += 1u;
        row += 1u;
        for (unsigned int member = 0u; one.open && (member < one.count); member += 1u)
        {
            unsigned int job = 0u;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_job_runs_store.order,
                                    .offset = (unsigned long long)(one.first + member) * sizeof(job),
                                    .dst = &job,
                                    .bytes = sizeof(job)});
            unsigned char passes_1 = 0u;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = s_job_runs_store.passes, .offset = job, .dst = &passes_1, .bytes = sizeof(passes_1)});

            if (!passes_1)
            {
                continue;
            }
            const unsigned int flags = ((job == store->chosen) ? JOB_RUN_CHOSEN : 0u) |
                                       (EMBED_CALL(job_live, RowsCtx, .job = job) ? JOB_RUN_LIVE : 0u);
            EMBED_CALL(section_put, RowsCtx, .write = args->write, .at = at, .start = row, .count = 1u,
                       .type = JOB_RUN_JOB, .item = job, .flags = flags);
            at += 1u;
            row += 1u;
            if (job != store->chosen)
            {
                continue;
            }
            const unsigned int positioned =
                EMBED_CALL(chosen_positioned, RowsCtx, .write = args->write, .at = at, .start = row, .job = job);
            // the call reads the rows that the chosen job's sections take as it sets them out. A count of sections
            // alone reads no rows
            for (unsigned int each = 0u; args->write && (each < positioned) && (at + each < JOB_RUNS_SECTIONS_MAX);
                 each += 1u)
            {
                JobRunsSection section;
                (void)g_platform_guard->movable_buf_read(
                    &(CarcerMovableCfg){.cell = s_job_runs_store.section[at + each],
                                        .offset = 0ULL,
                                        .dst = &section,
                                        .bytes = sizeof(section)});
                row += section.count;
            }
            at += positioned;
        }
    }
    return at;
}

// the place of the section the row `row_at` is in: the last whose first row is at max it
EMBED_INLINE unsigned int section_at(const RowsCtx *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    unsigned int low = 0u;
    unsigned int high = store->sections;
    while ((high - low) > 1u)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        JobRunsSection section;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_job_runs_store.section[middle], .offset = 0ULL, .dst = &section, .bytes = sizeof(section)});
        if (section.start <= args->row_at)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// whether the `length` bytes at `text` are as one of the words of the `other_length` bytes at `other`, a space
// between them
EMBED_INLINE int word_among(const RowsCtx *args)
{
    for (unsigned long long at = 0ULL; at < args->other_length;)
    {
        // the word's end at the next space, found a word at a time
        const unsigned long long end =
            EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->other, .at = at,
                       .size = args->other_length, .set = " ");
        if (((end - at) == args->length) &&
            (memor.cmp(&(MemoriaCfg){.src = args->other + at, .other = args->text, .bytes = args->length}) == 0))
        {
            return 1;
        }
        at = end + 1ULL;
    }
    return 0;
}

// the label of the choice of the `length` bytes at `text` from the message catalog, or NULL where the choice has none:
// a binary search of s_choice_labels
EMBED_INLINE const char *choice_label(const RowsCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = (unsigned int)(sizeof(s_choice_labels) / sizeof(s_choice_labels[0]));
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const char *const value = s_choice_labels[middle].value;
        const unsigned long long value_length = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = NAME_MAX_LEN});
        const unsigned long long shorter = (value_length < args->length) ? value_length : args->length;
        // the first different byte orders the two, and else the shorter goes first
        const embed_iword bytes = memor.cmp(&(MemoriaCfg){.src = value, .other = args->text, .bytes = shorter});
        const embed_iword order =
            (bytes != 0) ? bytes : ((value_length < args->length) ? -1 : ((value_length > args->length) ? 1 : 0));
        if (order == 0)
        {
            return command_line_message(s_choice_labels[middle].label);
        }
        if (order < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return NULL;
}

static void job_runs_sections_settle(const RunnerJobRunsCtx *args)
{
    (void)args;
    JobRunsStore *const store = &s_job_runs_store;
    const unsigned int was_rows = store->rows;
    const unsigned int was_sections = store->sections;
    const unsigned int count = EMBED_CALL(sections_positioned, RowsCtx, .write = 0);
    store->sections = (count <= JOB_RUNS_SECTIONS_MAX) ? count : JOB_RUNS_SECTIONS_MAX;
    if (store->sections != 0u)
    {
        (void)EMBED_CALL(sections_positioned, RowsCtx, .write = 1);
    }
    for (unsigned int at = store->sections; at < was_sections; at += 1u)
    {
        (void)g_platform_guard->movable_buf_release(store->section[at], g_job_runs_owner);
        store->section[at] = NULL;
    }
    JobRunsSection last = {0};
    if (store->sections != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_job_runs_store.section[store->sections - 1u],
                                .offset = 0ULL,
                                .dst = &last,
                                .bytes = sizeof(last)});
    }
    store->rows = last.start + last.count;
    store->rows_before = (store->rows > was_rows) ? was_rows : store->rows;
}

unsigned int job_runs_row_count(const JobRunsRowCfg *args)
{
    (void)args;
    return s_job_runs_store.rows;
}

int job_runs_row_read(const JobRunsRowCfg *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    if (args->row_at >= store->rows)
    {
        return 0;
    }
    JobRunsSection section;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_job_runs_store.section[EMBED_CALL(section_at, RowsCtx, .row_at = args->row_at)],
                            .offset = 0ULL,
                            .dst = &section,
                            .bytes = sizeof(section)});
    const unsigned int offset = args->row_at - section.start;
    const Catalog *const catalog = store->catalog;
    JobRunRow *const row = args->row_out;
    *row = (JobRunRow){0};
    row->type = section.type;
    row->flags = section.flags;
    switch (section.type)
    {
    case JOB_RUN_GROUP:
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_job_runs_store.group[section.item],
                                                                     .offset = 0ULL,
                                                                     .dst = &s_row_group,
                                                                     .bytes = sizeof(s_row_group)});
        row->text = s_row_group.name;
        row->second = s_row_group.listed_text;
        row->second_length = s_row_group.listed_length;
        row->number = s_row_group.listed;
        break;
    case JOB_RUN_JOB: {
        const CatalogJob *const job = &catalog->job[section.item];
        const char *const title =
            EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog, .text_u32 = job->title);
        row->text = (title[0] != '\0') ? title
                                       : EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog,
                                                    .text_u32 = job->id);
        row->depth = 1u;
        break;
    }
    case JOB_RUN_ABOUT: {
        const CatalogJob *const job = &catalog->job[section.item];
        row->text = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog, .text_u32 = job->file);
        row->second =
            EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog, .text_u32 = job->about);
        row->depth = 2u;
        break;
    }
    case JOB_RUN_PARAM:
    case JOB_RUN_CHOICE: {
        const Param *const param = &catalog->param[catalog->job[store->chosen].param_first + section.item];
        const unsigned long long length =
            EMBED_CALL(job_runs_internal.form_value, RunnerJobRunsCtx, .param = section.item, .value_out = s_row_value);
        // a choice of many holds its values as words with a space between them, and a choice of one holds one value
        const int many =
            cellul.eq(&(CatenaFinitaCfg){.src = param->type, .other = JOB_RUNS_TYPE_MANY, .cap = NAME_MAX_LEN});
        if (section.type == JOB_RUN_CHOICE)
        {
            const char *const choice = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog,
                                                  .text_u32 = catalog->list[param->first + offset]);
            const unsigned long long choice_length =
                cellul.len(&(CatenaFinitaCfg){.src = choice, .cap = JOB_RUNS_FIELD_MAX});
            const int chosen =
                many ? EMBED_CALL(word_among, RowsCtx, .text = choice, .length = choice_length, .other = s_row_value,
                                  .other_length = length)
                     : ((length == choice_length) &&
                        (memor.cmp(&(MemoriaCfg){.src = s_row_value, .other = choice, .bytes = length}) == 0));
            row->flags |= chosen ? JOB_RUN_CHOSEN : 0u;
            const char *const label = EMBED_CALL(choice_label, RowsCtx, .text = choice, .length = choice_length);
            row->text = (label != NULL) ? label : choice;
            row->depth = 3u;
            break;
        }
        row->text = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog, .text_u32 = param->key);
        row->second = s_row_value;
        row->second_length = length;
        if (length == 0ULL)
        {
            row->second =
                EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog, .text_u32 = param->fallback);
            row->second_length = cellul.len(&(CatenaFinitaCfg){.src = row->second, .cap = JOB_RUNS_FIELD_MAX});
            row->flags |= (row->second_length != 0ULL) ? JOB_RUN_DEFAULTED : 0u;
        }
        // the value of a choice of one shows its label where it has one
        const int one = cellul.eq(&(CatenaFinitaCfg){.src = param->type, .other = "choice", .cap = NAME_MAX_LEN});
        const char *const label =
            one ? EMBED_CALL(choice_label, RowsCtx, .text = row->second, .length = row->second_length) : NULL;
        if (label != NULL)
        {
            row->second = label;
            row->second_length = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = POOL_BYTES});
        }
        row->depth = 2u;
        break;
    }
    case JOB_RUN_RUN:
    case JOB_RUN_END: {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_job_runs_store.run[section.item], .offset = 0ULL, .dst = &s_row_run, .bytes = sizeof(s_row_run)});
        const unsigned int from = (section.type == JOB_RUN_END) ? s_row_run.word_at : 0u;
        row->text = s_row_run.state + from;
        row->text_length = s_row_run.state_length - from;
        row->number = s_row_run.run;
        row->depth = (section.type == JOB_RUN_END) ? 3u : 2u;
        break;
    }
    default: {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_job_runs_store.run[section.item], .offset = 0ULL, .dst = &s_row_run, .bytes = sizeof(s_row_run)});
        JobRunsRings *const rings = s_row_run.rings;
        // the line's record is the segment `offset` past the line ring's front
        size_t front = 0u;
        (void)anularis.seg_front(&(AnularisCfg){.ring = &rings->line, .out_index = &front});
        JobRunsLine line;
        memor.cpy(&(MemoriaCfg){.dst = &line,
                                .src = anularis.seg_at(&(AnularisCfg){
                                    .ring = &rings->line, .index = MMGR_RING_WRAP(front + offset, LINES_MAX)}),
                                .bytes = sizeof(line)});
        row->text = s_row_text;
        // the line's plain bytes out of the text ring. They are ahead of its tail by the bytes put before them, less
        // the bytes consumed since. That difference wraps right in the unsigned int
        const unsigned long long text_length =
            (line.length < JOB_RUNS_LINE_MAX) ? line.length : JOB_RUNS_LINE_MAX - 1ULL;
        anularis.peek(&(AnularisCfg){.ring = &rings->text,
                                     .offset = line.start - rings->text_taken,
                                     .dst = (embed_u8 *)(void *)s_row_text,
                                     .bytes = text_length});
        s_row_text[text_length] = '\0';
        row->text_length = text_length;
        row->stream = line.stream;
        row->number = s_row_run.run;
        row->depth = 3u;
        row->flags |= job_runs_selected() ? JOB_RUN_SELECTED : 0u;
        break;
    }
    }
    // a text that is not a run's or a value's carries its end, its bytes counted to it
    if ((row->text != NULL) && (row->text_length == 0ULL) && (section.type != JOB_RUN_LINE))
    {
        row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text, .cap = LINES_TEXT});
    }
    if ((row->second != NULL) && (row->second_length == 0ULL))
    {
        row->second_length = cellul.len(&(CatenaFinitaCfg){.src = row->second, .cap = LINES_TEXT});
    }
    return 1;
}

int job_runs_line_read(const JobRunsRowCfg *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    if (args->row_at >= store->rows)
    {
        return 0;
    }
    JobRunsSection section;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_job_runs_store.section[EMBED_CALL(section_at, RowsCtx, .row_at = args->row_at)],
                            .offset = 0ULL,
                            .dst = &section,
                            .bytes = sizeof(section)});
    if (section.type != JOB_RUN_LINE)
    {
        return 0;
    }
    JobRunsRun run;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_job_runs_store.run[section.item], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
    JobRunsRings *const rings = run.rings;
    // the line's record is the segment `row_at - start` past the line ring's front
    size_t front = 0u;
    (void)anularis.seg_front(&(AnularisCfg){.ring = &rings->line, .out_index = &front});
    JobRunsLine line;
    memor.cpy(&(MemoriaCfg){
        .dst = &line,
        .src = anularis.seg_at(&(AnularisCfg){
            .ring = &rings->line, .index = MMGR_RING_WRAP(front + (args->row_at - section.start), LINES_MAX)}),
        .bytes = sizeof(line)});
    // the line's plain bytes out of the text ring. They are ahead of its tail by the bytes put before them, less the
    // bytes consumed since. That difference wraps right in the unsigned int. Also its spans, one segment each from its
    // first
    const unsigned long long length = (line.length < JOB_RUNS_LINE_MAX) ? line.length : JOB_RUNS_LINE_MAX - 1ULL;
    anularis.peek(&(AnularisCfg){.ring = &rings->text,
                                 .offset = line.start - rings->text_taken,
                                 .dst = (embed_u8 *)(void *)s_line_text,
                                 .bytes = length});
    s_line_text[length] = '\0';
    const unsigned int spans = (line.spans < JOB_RUNS_LINE_SPANS) ? line.spans : JOB_RUNS_LINE_SPANS;
    for (unsigned int at = 0u; at < spans; at += 1u)
    {
        memor.cpy(
            &(MemoriaCfg){.dst = &s_line_spans[at],
                          .src = anularis.seg_at(&(AnularisCfg){
                              .ring = &rings->span, .index = MMGR_RING_WRAP(line.span_first + at, JOB_RUNS_SPANS_MAX)}),
                          .bytes = sizeof(s_line_spans[0])});
    }
    *args->line_out = (JobRunLine){s_line_text, length, (spans != 0u) ? s_line_spans : NULL, spans, line.stream};
    return 1;
}

// The job `job` chosen, with its id and its end in the store, and its newest run displayed. Where `write` is 1 and the
// job is the chosen one, the call lets it go instead. The form starts empty
EMBED_INLINE void job_choose(const RowsCtx *args)
{
    JobRunsStore *const store = &s_job_runs_store;
    store->chosen = (args->write && (store->chosen == args->job)) ? CATALOG_NONE : args->job;
    const char *const id = (store->chosen != CATALOG_NONE)
                               ? EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = store->catalog,
                                            .text_u32 = store->catalog->job[args->job].id)
                               : NULL;
    const unsigned long long length =
        (id != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = id, .cap = PATH_MAX_LEN - 1ULL}) : 0ULL;
    if (length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = store->chosen_id, .src = id, .bytes = length});
    }
    store->chosen_id[length] = '\0';
    store->displayed = 0ULL;
    for (unsigned int at = 0u; at < store->runs; at += 1u)
    {
        JobRunsRun run;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_job_runs_store.run[at], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
        store->displayed = (run.job == store->chosen) ? run.run : store->displayed;
    }
    EMBED_CALL(job_runs_internal.form_clear, RunnerJobRunsCtx, .values = NULL);
}

int job_runs_choose(const JobRunsRowCfg *args)
{
    const Catalog *const catalog = s_job_runs_store.catalog;
    if ((catalog == NULL) || (args->id == NULL))
    {
        return 0;
    }
    for (unsigned int job = 0u; job < catalog->jobs; job += 1u)
    {
        const char *const id = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog,
                                          .text_u32 = catalog->job[job].id);
        if (cellul.eq(&(CatenaFinitaCfg){.src = id, .other = args->id, .cap = PATH_MAX_LEN}))
        {
            if (!args->chosen_stays)
            {
                EMBED_CALL(job_choose, RowsCtx, .job = job, .write = 0);
                EMBED_CALL(job_runs_internal.sections_settle, RunnerJobRunsCtx, .values = NULL);
            }
            if (args->path_out != NULL)
            {
                VerbaLinea path = {args->path_out, PATH_MAX_LEN, 0ULL};
                mmgr_line_put(&path, EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = catalog,
                                                .text_u32 = catalog->job[job].file));
                (void)mmgr_line_finish(&path);
            }
            return 1;
        }
    }
    return 0;
}

int job_runs_menu(const JobRunsRowCfg *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    if (args->row_at >= store->rows)
    {
        return 0;
    }
    JobRunsSection section;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_job_runs_store.section[EMBED_CALL(section_at, RowsCtx, .row_at = args->row_at)],
                            .offset = 0ULL,
                            .dst = &section,
                            .bytes = sizeof(section)});
    if (section.type == JOB_RUN_JOB)
    {
        // the rows run with the job's id, which each row copies
        const char *const id = EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = store->catalog,
                                          .text_u32 = store->catalog->job[section.item].id);
        menus_own_begin();
        (void)menus_own_named(&(MenusCfg){.command = "job-start", .item_args = id});
        if (EMBED_CALL(job_live, RowsCtx, .job = section.item))
        {
            (void)menus_own_named(&(MenusCfg){.command = "job-stop", .item_args = id});
        }
        menus_own_line();
        (void)menus_own_named(&(MenusCfg){.command = "job-edit", .item_args = id});
        (void)menus_own_named(&(MenusCfg){.command = "job-copy-path", .item_args = id});
        return 1;
    }
    if (section.type != JOB_RUN_LINE)
    {
        return 0;
    }
    // Copy runs with the row's number, and Copy all and Select all with no word
    char number[24];
    VerbaLinea line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal(&line, args->row_at, 1u);
    (void)mmgr_line_finish(&line);
    menus_own_begin();
    (void)menus_own_named(&(MenusCfg){.command = "output-copy", .item_args = number});
    (void)menus_own_named(&(MenusCfg){.command = "output-copy-all", .item_args = ""});
    (void)menus_own_named(&(MenusCfg){.command = "output-select-all", .item_args = ""});
    return 1;
}

void job_runs_select_all(void)
{
    s_job_runs_store.lines_selected = s_job_runs_store.displayed;
}

int job_runs_selected(void)
{
    return (s_job_runs_store.lines_selected != 0ULL) && (s_job_runs_store.lines_selected == s_job_runs_store.displayed);
}

int job_runs_row_press(const JobRunsRowCfg *args)
{
    JobRunsStore *const store = &s_job_runs_store;
    store->lines_selected = 0ULL;
    if (args->row_at >= store->rows)
    {
        return 0;
    }
    JobRunsSection section;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_job_runs_store.section[EMBED_CALL(section_at, RowsCtx, .row_at = args->row_at)],
                            .offset = 0ULL,
                            .dst = &section,
                            .bytes = sizeof(section)});
    const unsigned int item = section.item;
    switch (section.type)
    {
    case JOB_RUN_GROUP: {
        JobRunsGroup group;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_job_runs_store.group[item], .offset = 0ULL, .dst = &group, .bytes = sizeof(group)});
        group.open = !group.open;
        (void)EMBED_CALL(job_runs_cells.group_write, JobRunsCellCfg, .at = item, .group = &group);
        break;
    }
    case JOB_RUN_JOB:
        EMBED_CALL(job_choose, RowsCtx, .job = item, .write = 1);
        break;
    case JOB_RUN_PARAM: {
        store->focus = item;
        EMBED_CALL(job_runs_internal.sections_settle, RunnerJobRunsCtx, .values = NULL);
        const Param *const param = &store->catalog->param[store->catalog->job[store->chosen].param_first + item];
        return !EMBED_CALL(type_chosen, RowsCtx, .text = param->type);
    }
    case JOB_RUN_CHOICE:
        EMBED_CALL(job_runs_internal.choice_take, RunnerJobRunsCtx, .param = item,
                   .choice = args->row_at - section.start);
        return 0;
    case JOB_RUN_RUN: {
        JobRunsRun run;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_job_runs_store.run[item], .offset = 0ULL, .dst = &run, .bytes = sizeof(run)});
        store->displayed = run.run;
        break;
    }
    default:
        return 0;
    }
    EMBED_CALL(job_runs_internal.sections_settle, RunnerJobRunsCtx, .values = NULL);
    return 0;
}

unsigned int job_runs_follow(const JobRunsScrollCfg *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    const int was_last = (args->scroll_top + args->capacity) >= store->rows_before;
    return (was_last && (store->rows > args->capacity)) ? store->rows - args->capacity : args->scroll_top;
}

// The Run pane's filter and form (job_runs.h). The reader types the filter into its cell. The call
// sets anew a byte for each job as the filter changes, 1 where its id, title or about contains the filter. With it goes
// each group's count of the jobs that pass the filter.
//
// The form of the chosen job is one cell, taken at its max as the reader chooses the job. It holds a start for each
// param and one past the last, then the values' bytes one after another, JOB_RUNS_FIELD_MAX a param. The values
// after a changed one move in place. A choice of many is a word among the value's words, with a space between them.

typedef struct
{
    unsigned int param;
    const char *bytes;
    unsigned long long length;
    const char *type;
    const char *text;
    unsigned int text_at;
    unsigned int *starts;
} FormCtx;

// the param `param` of the job chosen
EMBED_INLINE const Param *form_param(const FormCtx *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    return &store->catalog->param[store->catalog->job[store->chosen].param_first + args->param];
}

// the text at `text_at` of the catalog listed
EMBED_INLINE const char *form_text(const FormCtx *args)
{
    return EMBED_CALL(catalog_text_table.at, CatalogTextCfg, .catalog_read = s_job_runs_store.catalog,
                      .text_u32 = args->text_at);
}

// the bytes the form's starts take: one a param and one past them
EMBED_INLINE unsigned long long form_starts_bytes(const FormCtx *args)
{
    (void)args;
    return (s_job_runs_store.form_params + 1ULL) * sizeof(unsigned int);
}

// the value of the param `param`, the `length` bytes at `bytes`. The values after it move in place by the change in its
// bytes, through a cell of the call's own. The call writes the value and moves the starts after it
EMBED_INLINE void form_set(const FormCtx *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    if ((store->form == NULL) || (args->param >= store->form_params))
    {
        return;
    }
    const unsigned int params = store->form_params;
    unsigned int starts[JOB_RUNS_PARAMS_MAX + 1u];
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_job_runs_store.form,
                            .offset = 0ULL,
                            .dst = starts,
                            .bytes = EMBED_CALL(form_starts_bytes, FormCtx, .param = 0u)});
    const unsigned long long values_at = EMBED_CALL(form_starts_bytes, FormCtx, .param = 0u);
    const unsigned long long before = starts[args->param + 1u] - starts[args->param];
    const unsigned long long tail = starts[params] - starts[args->param + 1u];
    if (tail != 0ULL)
    {
        char *const moved = g_platform_guard->temporary_buf_alloc(tail, g_job_runs_owner);
        if (moved == NULL)
        {
            return;
        }
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = store->form, .offset = values_at + starts[args->param + 1u], .dst = moved, .bytes = tail});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = store->form,
                                .offset = values_at + starts[args->param] + args->length,
                                .src = moved,
                                .bytes = tail});
        g_platform_guard->buf_release(moved, g_job_runs_owner);
    }
    if (args->length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = store->form, .offset = values_at + starts[args->param], .src = args->bytes, .bytes = args->length});
    }
    for (unsigned int at = args->param + 1u; at <= params; at += 1u)
    {
        // JOB_RUNS_FIELD_MAX bounds each value, and the starts are far inside an unsigned int
        starts[at] = (unsigned int)(starts[at] - before + args->length);
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = store->form, .offset = 0ULL, .src = starts, .bytes = values_at});
}

// whether `type` is the param type `text`
EMBED_INLINE int form_type_is(const FormCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->type, .other = args->text, .cap = NAME_MAX_LEN});
}

static void job_runs_form_clear(const RunnerJobRunsCtx *args)
{
    (void)args;
    JobRunsStore *const store = &s_job_runs_store;
    (void)g_platform_guard->movable_buf_release(store->form, g_job_runs_owner);
    store->form = NULL;
    store->form_params = 0u;
    store->focus = JOB_RUNS_FILTER;
    if (store->chosen == CATALOG_NONE)
    {
        return;
    }
    // the form's cell at its max for the job's params, the pane's own bound on them: the starts and a value's bytes a
    // param
    const unsigned int listed = store->catalog->job[store->chosen].params;
    const unsigned int params = (listed <= JOB_RUNS_PARAMS_MAX) ? listed : JOB_RUNS_PARAMS_MAX;
    const unsigned long long bytes =
        ((params + 1ULL) * sizeof(unsigned int)) + ((unsigned long long)params * JOB_RUNS_FIELD_MAX);
    store->form = g_platform_guard->movable_buf_alloc(bytes, g_job_runs_owner);
    if (store->form != NULL)
    {
        const unsigned int starts[JOB_RUNS_PARAMS_MAX + 1u] = {0u};
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = store->form, .offset = 0ULL, .src = starts, .bytes = (params + 1ULL) * sizeof(unsigned int)});
        store->form_params = params;
    }
}

static unsigned long long job_runs_form_value(const RunnerJobRunsCtx *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    if ((store->form == NULL) || (args->param >= store->form_params))
    {
        args->value_out[0] = '\0';
        return 0ULL;
    }
    unsigned int starts[JOB_RUNS_PARAMS_MAX + 1u];
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_job_runs_store.form,
                            .offset = 0ULL,
                            .dst = starts,
                            .bytes = EMBED_CALL(form_starts_bytes, FormCtx, .param = 0u)});
    const unsigned long long length = starts[args->param + 1u] - starts[args->param];
    if (length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = store->form,
                                .offset = EMBED_CALL(form_starts_bytes, FormCtx, .param = 0u) + starts[args->param],
                                .dst = args->value_out,
                                .bytes = length});
    }
    args->value_out[length] = '\0';
    return length;
}

static void job_runs_filter_apply(const RunnerJobRunsCtx *args)
{
    (void)args;
    JobRunsStore *const store = &s_job_runs_store;
    const Catalog *const catalog = store->catalog;
    // the filter copied out of the typed text's cell
    char filter[JOB_RUNS_FIELD_MAX];
    (void)EMBED_CALL(text_typed.copy, TypedCfg, .typed = &store->filter, .dst = filter, .capacity = sizeof(filter));
    for (unsigned int group = 0u; group < store->groups; group += 1u)
    {
        JobRunsGroup one;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_job_runs_store.group[group], .offset = 0ULL, .dst = &one, .bytes = sizeof(one)});
        one.listed = 0u;
        for (unsigned int member = 0u; member < one.count; member += 1u)
        {
            unsigned int place = 0u;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_job_runs_store.order,
                                    .offset = (unsigned long long)(one.first + member) * sizeof(place),
                                    .dst = &place,
                                    .bytes = sizeof(place)});
            const CatalogJob *const job = &catalog->job[place];
            const int passes =
                (filter[0] == '\0') ||
                EMBED_CALL(command_line_internal.contains_word, CommandLineCommandLineCtx,
                           .text = EMBED_CALL(form_text, FormCtx, .text_at = job->id), .word_text = filter) ||
                EMBED_CALL(command_line_internal.contains_word, CommandLineCommandLineCtx,
                           .text = EMBED_CALL(form_text, FormCtx, .text_at = job->title), .word_text = filter) ||
                EMBED_CALL(command_line_internal.contains_word, CommandLineCommandLineCtx,
                           .text = EMBED_CALL(form_text, FormCtx, .text_at = job->about), .word_text = filter);
            // whether the job exists is 0 or 1, which a byte carries
            const unsigned char is = (unsigned char)passes;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = store->passes, .offset = place, .src = &is, .bytes = sizeof(is)});
            one.listed += passes ? 1u : 0u;
        }
        VerbaLinea digits = {one.listed_text, sizeof(one.listed_text), 0ULL};
        mmgr_line_decimal(&digits, one.listed, 1u);
        // an unsigned int's digits are fewer than the array's
        one.listed_length = mmgr_line_ok(&digits) ? (unsigned int)digits.at : 0u;
        (void)EMBED_CALL(job_runs_cells.group_write, JobRunsCellCfg, .at = group, .group = &one);
    }
    EMBED_CALL(job_runs_internal.sections_settle, RunnerJobRunsCtx, .values = NULL);
}

static void job_runs_values_fill(const RunnerJobRunsCtx *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    EMBED_CALL(catalog_key_values.values_begin, CatalogKeyValuesCfg, .values_out = args->values);
    char value[JOB_RUNS_FIELD_MAX];
    for (unsigned int param = 0u; param < store->form_params; param += 1u)
    {
        const Param *const one = EMBED_CALL(form_param, FormCtx, .param = param);
        const char *const key = EMBED_CALL(form_text, FormCtx, .text_at = one->key);
        const unsigned long long length =
            EMBED_CALL(job_runs_internal.form_value, RunnerJobRunsCtx, .param = param, .value_out = value);
        if (length == 0ULL)
        {
            const char *const fallback = EMBED_CALL(form_text, FormCtx, .text_at = one->fallback);
            if (fallback[0] != '\0')
            {
                EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = args->values,
                           .key = key, .value = fallback);
            }
            continue;
        }
        // each word of a choice of many a value of its own, any other value whole, each with its end
        const int many = EMBED_CALL(form_type_is, FormCtx, .type = one->type, .text = JOB_RUNS_TYPE_MANY);
        char field_text[JOB_RUNS_FIELD_MAX];
        for (unsigned long long at = 0ULL; at < length;)
        {
            // the field runs to the next space where the form takes many, else to the end of the value
            const unsigned long long end =
                (many && (at < length))
                    ? at + cellul.span_not(&(CatenaFinitaCfg){.src = &value[at], .cap = length - at, .other = " "})
                    : ((at < length) ? length : at);
            if (end > at)
            {
                memor.cpy(&(MemoriaCfg){.dst = field_text, .src = value + at, .bytes = end - at});
                field_text[end - at] = '\0';
                EMBED_CALL(catalog_key_values.values_append, CatalogKeyValuesCfg, .values_out = args->values,
                           .key = key, .value = field_text);
            }
            at = end + 1ULL;
        }
    }
}

static void job_runs_choice_take(const RunnerJobRunsCtx *args)
{
    const JobRunsStore *const store = &s_job_runs_store;
    const Param *const one = EMBED_CALL(form_param, FormCtx, .param = args->param);
    const char *const choice =
        EMBED_CALL(form_text, FormCtx, .text_at = store->catalog->list[one->first + args->choice]);
    const unsigned long long choice_length = cellul.len(&(CatenaFinitaCfg){.src = choice, .cap = JOB_RUNS_FIELD_MAX});
    char value[JOB_RUNS_FIELD_MAX];
    const unsigned long long length =
        EMBED_CALL(job_runs_internal.form_value, RunnerJobRunsCtx, .param = args->param, .value_out = value);
    if (!EMBED_CALL(form_type_is, FormCtx, .type = one->type, .text = JOB_RUNS_TYPE_MANY))
    {
        const int same = (length == choice_length) &&
                         (memor.cmp(&(MemoriaCfg){.src = value, .other = choice, .bytes = length}) == 0);
        EMBED_CALL(form_set, FormCtx, .param = args->param, .bytes = choice, .length = same ? 0ULL : choice_length);
        return;
    }
    // the value's words written again without the choice where it is among them, else with it after them
    char turned[JOB_RUNS_FIELD_MAX];
    VerbaLinea line = {turned, sizeof(turned), 0ULL};
    int found = 0;
    for (unsigned long long at = 0ULL; at < length;)
    {
        // the word's end at the next space, found a word at a time
        const unsigned long long end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = value,
                                                  .at = at, .size = length, .set = " ");
        const int same = ((end - at) == choice_length) &&
                         (memor.cmp(&(MemoriaCfg){.src = value + at, .other = choice, .bytes = choice_length}) == 0);
        found = found || same;
        if (!same && (end > at))
        {
            mmgr_line_put(&line, (line.at != 0ULL) ? " " : "");
            mmgr_line_put_n(&line, value + at, end - at);
        }
        at = end + 1ULL;
    }
    if (!found)
    {
        mmgr_line_put(&line, (line.at != 0ULL) ? " " : "");
        mmgr_line_put_n(&line, choice, choice_length);
    }
    if (mmgr_line_ok(&line))
    {
        EMBED_CALL(form_set, FormCtx, .param = args->param, .bytes = turned, .length = line.at);
    }
}

void job_runs_type(const JobRunsFieldCfg *args)
{
    JobRunsStore *const store = &s_job_runs_store;
    if ((store->focus == JOB_RUNS_FILTER) || (store->focus >= store->form_params))
    {
        EMBED_CALL(text_typed.put, TypedCfg, .typed = &store->filter, .text = args->bytes, .size = args->length,
                   .max = JOB_RUNS_FIELD_MAX, .owner = g_job_runs_owner);
        EMBED_CALL(job_runs_internal.filter_apply, RunnerJobRunsCtx, .values = NULL);
        return;
    }
    // the bytes typed up to a control character put after the value, the value at max JOB_RUNS_FIELD_MAX bytes
    // with its end
    char joined[JOB_RUNS_FIELD_MAX];
    const unsigned long long length =
        EMBED_CALL(job_runs_internal.form_value, RunnerJobRunsCtx, .param = store->focus, .value_out = joined);
    unsigned long long typed = 0ULL;
    // each byte read as the unsigned byte it is, a control character below 0x20
    while ((typed < args->length) && ((unsigned char)args->bytes[typed] >= 0x20u) &&
           (length + typed + 1ULL < JOB_RUNS_FIELD_MAX))
    {
        typed += 1ULL;
    }
    if (typed == 0ULL)
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = joined + length, .src = args->bytes, .bytes = typed});
    EMBED_CALL(form_set, FormCtx, .param = store->focus, .bytes = joined, .length = length + typed);
}

int job_runs_key(const JobRunsFieldCfg *args)
{
    JobRunsStore *const store = &s_job_runs_store;
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->key_name, .other = "Backspace", .cap = 16ULL}))
    {
        return 0;
    }
    if ((store->focus == JOB_RUNS_FILTER) || (store->focus >= store->form_params))
    {
        EMBED_CALL(text_typed.erase, TypedCfg, .typed = &store->filter, .owner = g_job_runs_owner);
        EMBED_CALL(job_runs_internal.filter_apply, RunnerJobRunsCtx, .values = NULL);
        return 1;
    }
    // the last character erased: its continuation bytes, each read as the unsigned byte it is, and its lead
    char value[JOB_RUNS_FIELD_MAX];
    const unsigned long long length =
        EMBED_CALL(job_runs_internal.form_value, RunnerJobRunsCtx, .param = store->focus, .value_out = value);
    unsigned long long left_length = length;
    while ((left_length != 0ULL) && (((unsigned char)value[left_length - 1ULL] & 0xc0u) == 0x80u))
    {
        left_length -= 1ULL;
    }
    left_length -= (left_length != 0ULL) ? 1ULL : 0ULL;
    if (left_length != length)
    {
        EMBED_CALL(form_set, FormCtx, .param = store->focus, .bytes = value, .length = left_length);
    }
    return 1;
}

unsigned long long job_runs_filter(const JobRunsFieldCfg *args)
{
    return EMBED_CALL(text_typed.copy, TypedCfg, .typed = &s_job_runs_store.filter, .dst = args->text_out,
                      .capacity = JOB_RUNS_FIELD_MAX);
}

int job_runs_filter_focused(const JobRunsFieldCfg *args)
{
    (void)args;
    return s_job_runs_store.focus == JOB_RUNS_FILTER;
}

void job_runs_filter_focus(const JobRunsFieldCfg *args)
{
    (void)args;
    s_job_runs_store.focus = JOB_RUNS_FILTER;
    EMBED_CALL(job_runs_internal.sections_settle, RunnerJobRunsCtx, .values = NULL);
}
