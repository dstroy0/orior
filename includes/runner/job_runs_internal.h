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
#ifndef CLI_RUNS_JOB_RUNS_INTERNAL_H
#define CLI_RUNS_JOB_RUNS_INTERNAL_H

#include "../command_line/command_line_internal.h"
#include "../command_line/rings.h"
#include "../text/typed.h"
#include "embed_ticket_ring.h"
#include "job_runs.h"
#include "memoria_anularis/memoria_anularis.h"
#include "runner.h"

// the field that takes the keys where no param has the focus: the filter
#define CLI_JOB_RUNS_FILTER 0xffffffffu

// the param types whose choices are the value itself: one of them, and several
#define CLI_JOB_RUNS_TYPE_CHOICE "choice"
#define CLI_JOB_RUNS_TYPE_MANY "many"

// the store's limits, each the places of one table of tokens:
//
// - the kept runs. Past them, the oldest ended run goes.
// - the params of a job that the form sets out.
// - the sections that the rows are in: a group's and a job's for each of the catalog's jobs, and the chosen job's.
// - a line's kept plain bytes, and the spans that one line carries.
// - the plain bytes and the spans that one run's window of CLI_LINES_MAX lines holds. The oldest lines go as a new one
//   needs the room.
// - the reports on their way from the runs' threads to the view's thread at once. Also the places of their ticket ring
//   as a two's power. Also the bytes of the places, the reports' part of the rings block.
#define CLI_JOB_RUNS_MAX 32u
#define CLI_JOB_RUNS_PARAMS_MAX 64u
#define CLI_JOB_RUNS_SECTIONS_MAX ((2u * CLI_LINE_JOBS) + 1u + (2u * CLI_JOB_RUNS_PARAMS_MAX) + (3u * CLI_JOB_RUNS_MAX))
#define CLI_JOB_RUNS_LINE_MAX 4096u
#define CLI_JOB_RUNS_LINE_SPANS 64u
#define CLI_JOB_RUNS_TEXT_MAX (CLI_LINES_MAX * 64u)
#define CLI_JOB_RUNS_SPANS_MAX (CLI_LINES_MAX * 4u)
#define CLI_JOB_RUNS_REPORTS_SHIFT 8u
#define CLI_JOB_RUNS_REPORTS_RING_BYTES ((1ULL << CLI_JOB_RUNS_REPORTS_SHIFT) * sizeof(EmbedTicketRingSlot))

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
} CliJobRunsGroup;

// A line of a run: the count of the run's text bytes put before its first, its bytes, and its stream. Also its spans:
// the segment of the first in the run's spans ring, and how many
typedef struct
{
    unsigned int start;
    unsigned int length;
    unsigned int stream;
    unsigned int span_first;
    unsigned int spans;
} CliJobRunsLine;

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
    CliJobRunsLine *line_bytes;
    CliTerminalXtermSpan *span_bytes;
    unsigned int text_put;
    unsigned int text_taken;
} CliJobRunsRings;
#define CLI_JOB_RUNS_SET_TEXT_AT 0ULL
#define CLI_JOB_RUNS_SET_LINE_AT CLI_RINGS_ALIGNED(CLI_JOB_RUNS_TEXT_MAX)
#define CLI_JOB_RUNS_SET_SPAN_AT                                                                                       \
    (CLI_JOB_RUNS_SET_LINE_AT + CLI_RINGS_ALIGNED((unsigned long long)CLI_LINES_MAX * sizeof(CliJobRunsLine)))
#define CLI_JOB_RUNS_SET_BYTES                                                                                         \
    (CLI_JOB_RUNS_SET_SPAN_AT +                                                                                        \
     CLI_RINGS_ALIGNED((unsigned long long)CLI_JOB_RUNS_SPANS_MAX * sizeof(CliTerminalXtermSpan)))
#define CLI_JOB_RUNS_RING_BYTES ((unsigned long long)CLI_JOB_RUNS_MAX * CLI_JOB_RUNS_SET_BYTES)

// the ring positions its byte stream and its segments only over counts of two's powers
EMBED_STATIC_ASSERT(MMGR_RING_POW2(CLI_JOB_RUNS_TEXT_MAX), "the text ring's bytes are a power of two");
EMBED_STATIC_ASSERT(MMGR_RING_POW2(CLI_LINES_MAX), "the line ring's segments are a power of two");
EMBED_STATIC_ASSERT(MMGR_RING_POW2(CLI_JOB_RUNS_SPANS_MAX), "the spans ring's segments are a power of two");

// A run: its number, and its job's place in the catalog, CLI_CATALOG_NONE where the catalog lists it no more. Also the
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
    CliJobRunsRings *rings;
    unsigned char *rings_taken;
} CliJobRunsRun;

// A section of the rows: its first row, its rows, their type, and the item they read. Also the group's place, the
// job's, and the param's among the job's or the run's. Last, the flags that its one row carries where it has one
typedef struct
{
    unsigned int start;
    unsigned int count;
    unsigned int type;
    unsigned int item;
    unsigned int flags;
} CliJobRunsSection;

// The store: the catalog that the tree's read is in, with its cell the store's own, and the listed catalog, that one or
// one passed. Also the groups' cells, one a group, and how many. Then the jobs in group order, and a byte for each job,
// 1 where the filter lets it through, each one cell of the listed jobs.
//
// Then the chosen job and its id with its end, empty for none. Also the runs' cells, one a run, and how many, and the
// displayed run's number, 0 for none. Then the sections' cells, one a section, how many there are, and the rows, with
// the rows before they last grew.
//
// Then the filter, and the form: a start for each param of the chosen job and one past them. Then the values' bytes,
// CLI_JOB_RUNS_FIELD_MAX a param. Also the focused param, CLI_JOB_RUNS_FILTER for the filter. Last, the refusal of the
// last start with its bytes
typedef struct
{
    CliCatalog own;
    const CliCatalog *catalog;
    const CarcerMovableEntry *group[CLI_LINE_JOBS];
    unsigned int groups;
    const CarcerMovableEntry *order;
    const CarcerMovableEntry *passes;
    unsigned int chosen;
    char chosen_id[CLI_PATH_MAX_LEN];
    const CarcerMovableEntry *run[CLI_JOB_RUNS_MAX];
    unsigned int runs;
    unsigned long long displayed;
    const CarcerMovableEntry *section[CLI_JOB_RUNS_SECTIONS_MAX];
    unsigned int sections;
    unsigned int rows;
    unsigned int rows_before;
    CliTyped filter;
    const CarcerMovableEntry *form;
    unsigned int form_params;
    unsigned int focus;
    char refusal[CLI_ERR_MSG_MAX_LEN];
    unsigned long long refusal_length;
    // the run whose every line Select all holds, 0 for none. Its lines show the selection only while it is the
    // displayed run
    unsigned long long lines_selected;
} CliJobRunsStore;

// the one store the three sources share, read and written on the view's thread alone (job_runs.c)
extern CliJobRunsStore g_cli_job_runs_store;

// the sink that a run the pane starts reports to. Its emit stores each event as a report from the run's thread
// (job_runs.c)
extern const CliRunSink cli_job_runs_sink;

// a group's, a run's or a section's copy written whole into the cell at `at`, with the cell taken where none is there.
// 1, or 0 where the cells cannot meet it (job_runs.c)
typedef struct
{
    unsigned int at;
    CliJobRunsGroup *group;
    CliJobRunsRun *run;
    const CliJobRunsSection *section;
} CliJobRunsCellCfg;
int cli_job_runs_group_write(const CliJobRunsCellCfg *args);
int cli_job_runs_run_write(const CliJobRunsCellCfg *args);
int cli_job_runs_section_write(const CliJobRunsCellCfg *args);

typedef struct
{
    int (*group_write)(const CliJobRunsCellCfg *args);
    int (*run_write)(const CliJobRunsCellCfg *args);
    int (*section_write)(const CliJobRunsCellCfg *args);
} CliJobRunsCellsNs;
EMBED_TABLE_LAYOUT(CliJobRunsCellsNs, group_write, run_write, section_write);
EMBED_TABLE_STORAGE CliJobRunsCellsNs cli_job_runs_cells EMBED_UNUSED = {
    .group_write = cli_job_runs_group_write,
    .run_write = cli_job_runs_run_write,
    .section_write = cli_job_runs_section_write,
};

typedef struct CliJobRunsCtx CliJobRunsCtx;

// the sections and the rows set out anew from the store (job_runs_rows.c)
void cli_job_runs_sections_settle(const CliJobRunsCtx *args);
// the form set out empty for the chosen job, none where none is (job_runs_form.c)
void cli_job_runs_form_clear(const CliJobRunsCtx *args);
// the byte for each job set anew from the filter, and each group's count of those it lets through
void cli_job_runs_filter_apply(const CliJobRunsCtx *args);
// the values of the form's params into `values`. Each param that the form leaves empty takes its default
void cli_job_runs_values_fill(const CliJobRunsCtx *args);
// the value of the param `param`, copied out of the form's cell into `value_out` of CLI_JOB_RUNS_FIELD_MAX bytes with
// its end. The call returns its bytes
unsigned long long cli_job_runs_form_value(const CliJobRunsCtx *args);
// the choice `choice` of the param `param` taken, or let go where the param already had it. A choice of many goes among
// the other taken ones
void cli_job_runs_choice_take(const CliJobRunsCtx *args);

struct CliJobRunsCtx
{
    CliValues *values;
    unsigned int param;
    unsigned int choice;
    char *value_out;
};

typedef struct
{
    void (*sections_settle)(const CliJobRunsCtx *args);
    void (*form_clear)(const CliJobRunsCtx *args);
    void (*filter_apply)(const CliJobRunsCtx *args);
    void (*values_fill)(const CliJobRunsCtx *args);
    unsigned long long (*form_value)(const CliJobRunsCtx *args);
    void (*choice_take)(const CliJobRunsCtx *args);
} CliJobRunsInternalNs;
EMBED_TABLE_LAYOUT(CliJobRunsInternalNs, sections_settle, form_clear, filter_apply, values_fill, form_value,
                   choice_take);
EMBED_TABLE_STORAGE CliJobRunsInternalNs cli_job_runs_internal EMBED_UNUSED = {
    .sections_settle = cli_job_runs_sections_settle,
    .form_clear = cli_job_runs_form_clear,
    .filter_apply = cli_job_runs_filter_apply,
    .values_fill = cli_job_runs_values_fill,
    .form_value = cli_job_runs_form_value,
    .choice_take = cli_job_runs_choice_take,
};

#endif
