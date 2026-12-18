// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job_runs_internal.h: the Run pane's store, as its three sources share it. It holds the listed catalog, the groups,
// the chosen job and its form, the runs with their lines, and the sections of the rows. Also the entries that one
// source answers for the others (job_runs.c, job_runs_rows.c, job_runs_form.c).
//
// Every group, run and section of the store is a movable cell of its own, taken as it comes and given back as it goes.
// Its token is in the store's table of its type. The jobs' order and their passes are each one cell with the size of
// the listed jobs, taken anew at each read. The call reads a record whole into a copy, and writes a copy back. A reader
// of a text copies it out. A run's lines are in MMgr's rings, over the pane's part of the rings block.
#ifndef RUNS_JOB_RUNS_INTERNAL_H
#define RUNS_JOB_RUNS_INTERNAL_H

#include "../command_line/command_line_internal.h"
#include "../command_line/rings.h"
#include "../text/typed.h"
#include "embed_ticket_ring.h"
#include "job_runs.h"
#include "memoria_anularis/memoria_anularis.h"
#include "runner.h"

// the field that takes the keys where no param has the focus: the filter
#define JOB_RUNS_FILTER 0xffffffffu

// the param types whose choices are the value itself: one of them, and several
#define JOB_RUNS_TYPE_CHOICE "choice"
#define JOB_RUNS_TYPE_MANY "many"

// the store's limits, each the places of one table of tokens:
//
// - the kept runs. Past them, the oldest ended run goes.
// - the params of a job that the form sets out.
// - the sections that the rows are in: a group's and a job's for each of the catalog's jobs, and the chosen job's.
// - a line's kept plain bytes, and the spans that one line carries.
// - the plain bytes and the spans that one run's window of LINES_MAX lines holds. The oldest lines go as a new one
//   needs the room.
// - the reports on their way from the runs' threads to the view's thread at once. Also the places of their ticket ring
//   as a two's power. Also the bytes of the places, the reports' part of the rings block.
#define JOB_RUNS_MAX 32u
#define JOB_RUNS_PARAMS_MAX 64u
#define JOB_RUNS_SECTIONS_MAX ((2u * LINE_JOBS) + 1u + (2u * JOB_RUNS_PARAMS_MAX) + (3u * JOB_RUNS_MAX))
#define JOB_RUNS_LINE_MAX 4096u
#define JOB_RUNS_LINE_SPANS 64u
#define JOB_RUNS_TEXT_MAX (LINES_MAX * 64u)
#define JOB_RUNS_SPANS_MAX (LINES_MAX * 4u)
#define JOB_RUNS_REPORTS_SHIFT 8u
#define JOB_RUNS_REPORTS_RING_BYTES ((1ULL << JOB_RUNS_REPORTS_SHIFT) * sizeof(EmbedTicketRingSlot))

// A group of the jobs: its name, and the place of its first job among the jobs in group order, and how many it has.
// Also how many of them the filter lets through, and that count's digits with their bytes. Last, whether it is open
typedef struct
{
    const char *name;
    unsigned int first;
    unsigned int count;
    unsigned int listed;
    char listed_text[12];
    unsigned int listed_length;
    int open;
} JobRunsGroup;

// A line of a run: the count of the run's text bytes put before its first, its bytes, and its stream. Also its spans:
// the segment of the first in the run's spans ring, and how many
typedef struct
{
    unsigned int start;
    unsigned int length;
    unsigned int stream;
    unsigned int span_first;
    unsigned int spans;
} JobRunsLine;

// The rings of a run's lines, MMgr's, over one set's span of the rings block. The plain text is a byte ring, and the
// line records and the spans are each a segment ring with a record a segment. With them go the bytes that each ring
// streams, and the text bytes ever put and ever consumed. Their difference places a line's bytes ahead of the text
// ring's tail.
//
// A set's span puts its text, its records and its spans each on the block's boundary. A set for each run that the pane
// holds makes its part
typedef struct
{
    mmgr_ring text;
    mmgr_ring line;
    mmgr_ring span;
    embed_u8 *text_bytes;
    JobRunsLine *line_bytes;
    TerminalXtermSpan *span_bytes;
    unsigned int text_put;
    unsigned int text_taken;
} JobRunsRings;
#define JOB_RUNS_SET_TEXT_AT 0ULL
#define JOB_RUNS_SET_LINE_AT RINGS_ALIGNED(JOB_RUNS_TEXT_MAX)
#define JOB_RUNS_SET_SPAN_AT                                                                                       \
    (JOB_RUNS_SET_LINE_AT + RINGS_ALIGNED((unsigned long long)LINES_MAX * sizeof(JobRunsLine)))
#define JOB_RUNS_SET_BYTES                                                                                         \
    (JOB_RUNS_SET_SPAN_AT +                                                                                        \
     RINGS_ALIGNED((unsigned long long)JOB_RUNS_SPANS_MAX * sizeof(TerminalXtermSpan)))
#define JOB_RUNS_RING_BYTES ((unsigned long long)JOB_RUNS_MAX * JOB_RUNS_SET_BYTES)

// the ring positions its byte stream and its segments only over counts of two's powers
EMBED_STATIC_ASSERT(MMGR_RING_POW2(JOB_RUNS_TEXT_MAX), "the text ring's bytes are a power of two");
EMBED_STATIC_ASSERT(MMGR_RING_POW2(LINES_MAX), "the line ring's segments are a power of two");
EMBED_STATIC_ASSERT(MMGR_RING_POW2(JOB_RUNS_SPANS_MAX), "the spans ring's segments are a power of two");

// A run: its number, and its job's place in the catalog, CATALOG_NONE where the catalog lists it no more. Also the
// job's id with its bytes, in a cell. Then whether it goes on, whether it got the stop, and its exit code where it has
// one. Then its state's words, `#n running` and the like, their bytes, and where the last word starts in them. Last,
// its lines' rings
typedef struct
{
    unsigned long long run;
    unsigned int job;
    const CarcerMovableEntry *job_id;
    unsigned long long job_id_length;
    int live;
    int stopped;
    int has_code;
    long long code;
    char state[48];
    unsigned int state_length;
    unsigned int word_at;
    JobRunsRings *rings;
    unsigned char *rings_taken;
} JobRunsRun;

// A section of the rows: its first row, its rows, their type, and the item they read. Also the group's place, the
// job's, and the param's among the job's or the run's. Last, the flags that its one row carries where it has one
typedef struct
{
    unsigned int start;
    unsigned int count;
    unsigned int type;
    unsigned int item;
    unsigned int flags;
} JobRunsSection;

// The store: the catalog that the tree's read is in, with its cell the store's own, and the listed catalog, that one or
// one passed. Also the groups' cells, one a group, and how many. Then the jobs in group order, and a byte for each job,
// 1 where the filter lets it through, each one cell of the listed jobs.
//
// Then the chosen job and its id with its end, empty for none. Also the runs' cells, one a run, and how many, and the
// displayed run's number, 0 for none. Then the sections' cells, one a section, how many there are, and the rows, with
// the rows before they last grew.
//
// Then the filter, and the form: a start for each param of the chosen job and one past them. Then the values' bytes,
// JOB_RUNS_FIELD_MAX a param. Also the focused param, JOB_RUNS_FILTER for the filter. Last, the refusal of the
// last start with its bytes
typedef struct
{
    Catalog own;
    const Catalog *catalog;
    const CarcerMovableEntry *group[LINE_JOBS];
    unsigned int groups;
    const CarcerMovableEntry *order;
    const CarcerMovableEntry *passes;
    unsigned int chosen;
    char chosen_id[PATH_MAX_LEN];
    const CarcerMovableEntry *run[JOB_RUNS_MAX];
    unsigned int runs;
    unsigned long long displayed;
    const CarcerMovableEntry *section[JOB_RUNS_SECTIONS_MAX];
    unsigned int sections;
    unsigned int rows;
    unsigned int rows_before;
    Typed filter;
    const CarcerMovableEntry *form;
    unsigned int form_params;
    unsigned int focus;
    char refusal[ERR_MSG_MAX_LEN];
    unsigned long long refusal_length;
    // the run whose every line Select all holds, 0 for none. Its lines show the selection only while it is the
    // displayed run
    unsigned long long lines_selected;
} JobRunsStore;

// the one store the three sources share, read and written on the view's thread alone (job_runs.c)
extern JobRunsStore g_job_runs_store;

// the sink that a run the pane starts reports to. Its emit stores each event as a report from the run's thread
// (job_runs.c)
extern const RunSink job_runs_sink;

// a group's, a run's or a section's copy written whole into the cell at `at`, with the cell taken where none is there.
// 1, or 0 where the cells cannot meet it (job_runs.c)
typedef struct
{
    unsigned int at;
    JobRunsGroup *group;
    JobRunsRun *run;
    const JobRunsSection *section;
} JobRunsCellCfg;
int job_runs_group_write(const JobRunsCellCfg *args);
int job_runs_run_write(const JobRunsCellCfg *args);
int job_runs_section_write(const JobRunsCellCfg *args);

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

typedef struct RunnerJobRunsCtx RunnerJobRunsCtx;

// the sections and the rows set out anew from the store (job_runs_rows.c)
void job_runs_sections_settle(const RunnerJobRunsCtx *args);
// the form set out empty for the chosen job, none where none is (job_runs_form.c)
void job_runs_form_clear(const RunnerJobRunsCtx *args);
// the byte for each job set anew from the filter, and each group's count of those it lets through
void job_runs_filter_apply(const RunnerJobRunsCtx *args);
// the values of the form's params into `values`. Each param that the form leaves empty takes its default
void job_runs_values_fill(const RunnerJobRunsCtx *args);
// the value of the param `param`, copied out of the form's cell into `value_out` of JOB_RUNS_FIELD_MAX bytes with
// its end. The call returns its bytes
unsigned long long job_runs_form_value(const RunnerJobRunsCtx *args);
// the choice `choice` of the param `param` taken, or let go where the param already had it. A choice of many goes among
// the other taken ones
void job_runs_choice_take(const RunnerJobRunsCtx *args);

struct RunnerJobRunsCtx
{
    Values *values;
    unsigned int param;
    unsigned int choice;
    char *value_out;
};

typedef struct
{
    void (*sections_settle)(const RunnerJobRunsCtx *args);
    void (*form_clear)(const RunnerJobRunsCtx *args);
    void (*filter_apply)(const RunnerJobRunsCtx *args);
    void (*values_fill)(const RunnerJobRunsCtx *args);
    unsigned long long (*form_value)(const RunnerJobRunsCtx *args);
    void (*choice_take)(const RunnerJobRunsCtx *args);
} JobRunsInternalNs;
EMBED_TABLE_LAYOUT(JobRunsInternalNs, sections_settle, form_clear, filter_apply, values_fill, form_value,
                   choice_take);
EMBED_TABLE_STORAGE JobRunsInternalNs job_runs_internal EMBED_UNUSED = {
    .sections_settle = job_runs_sections_settle,
    .form_clear = job_runs_form_clear,
    .filter_apply = job_runs_filter_apply,
    .values_fill = job_runs_values_fill,
    .form_value = job_runs_form_value,
    .choice_take = job_runs_choice_take,
};

#endif
