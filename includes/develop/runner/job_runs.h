// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// job_runs.h: the Run pane as the CLI carries it. It lists the tree's jobs by their group, with each group open or
// closed. It lists only those whose id, title or about contain the typed filter. Under the chosen job go its file and
// about, a field for each param, and the choices of the focused param under it. Then a row for each run of the job, and
// under the displayed run its lines. Each line is plain, with its color spans as the xterm reads them, and the end of a
// run that ended follows.
//
// The pane starts a job with the form's values, refuses it with the runner's sentence where the runner refuses them,
// and stops it. Its runs' threads push what they report on a ticket ring, and wake the view's thread, whose step takes
// it into the rows.
//
// The rows are in sections, each with its first row, and a binary search over those starts finds a row. The counts
// change as the data changes. The file job_runs.c holds the store, the sink and the runs, job_runs.c the sections
// and the rows, and job_runs.c the filter and the form.
#ifndef RUNS_JOB_RUNS_H
#define RUNS_JOB_RUNS_H
#include "../../base/pool/pool.h"
#include "../../program/command_line/catalog.h"
#include "../terminal/xterm.h"
#include "embed_dispatch_layout.h"

typedef struct JobRunsReportCfg JobRunsReportCfg;
typedef struct JobRunsWokenCfg JobRunsWokenCfg;
typedef struct JobRunsRootCfg JobRunsRootCfg;
typedef struct JobRunsRowCfg JobRunsRowCfg;
typedef struct JobRunsFieldCfg JobRunsFieldCfg;
typedef struct JobRunsScrollCfg JobRunsScrollCfg;
typedef struct JobRunsRunCfg JobRunsRunCfg;

// the ended runs of a job that the pane keeps. The oldest goes with its lines past them. Also the max bytes that the
// filter or a field takes with its end
#define JOB_RUNS_RETAINED 10u
#define JOB_RUNS_FIELD_MAX 4096u

// the rows' types: a group, a job, the chosen job's file and about, a param's field, and a choice of the focused param.
// Also a run of the chosen job, a line of the displayed run, and the end of the displayed run where it ended
#define JOB_RUN_GROUP 0u
#define JOB_RUN_JOB 1u
#define JOB_RUN_ABOUT 2u
#define JOB_RUN_PARAM 3u
#define JOB_RUN_CHOICE 4u
#define JOB_RUN_RUN 5u
#define JOB_RUN_LINE 6u
#define JOB_RUN_END 7u

// a row's flags: a group open, and the chosen job or a taken choice. Also a run that goes on, or a job with one that
// goes on. Then a required param, the field that takes the keys, and a param's default that shows for its empty value.
// Last, a run that ended with 0, one that ended otherwise or got the stop, and the displayed run
#define JOB_RUN_OPEN 0x001u
#define JOB_RUN_CHOSEN 0x002u
#define JOB_RUN_LIVE 0x004u
#define JOB_RUN_REQUIRED 0x008u
#define JOB_RUN_FOCUSED 0x010u
#define JOB_RUN_DEFAULTED 0x020u
#define JOB_RUN_OK 0x040u
#define JOB_RUN_FAILED 0x080u
#define JOB_RUN_DISPLAYED 0x100u
// a line of the displayed run while Select all holds every line of it
#define JOB_RUN_SELECTED 0x200u

// a line's stream: what a step wrote to its output, to its errors, and the command line a step runs
#define JOB_RUN_STDOUT 0u
#define JOB_RUN_STDERR 1u
#define JOB_RUN_COMMAND 2u

// what a run reports, in its order: its start, each line, and its end
#define JOB_RUNS_STARTED 0u
#define JOB_RUNS_LINE 1u
#define JOB_RUNS_ENDED 2u

// A row: its type, and its text and its bytes. That text is the group's name, the job's title, the file, or the param's
// key. Or it is the choice, the run's number and state, the line's plain text, or the end's word. Also a second text
// and its bytes: the about, the param's value, or its default. Then the guides it is in, its flags, a line's stream,
// and a number: the jobs that a group lists, or the run's
typedef struct
{
    unsigned int type;
    const char *text;
    unsigned long long text_length;
    const char *second;
    unsigned long long second_length;
    unsigned int depth;
    unsigned int flags;
    unsigned int stream;
    unsigned long long number;
} JobRunRow;

// A line of the run displayed: its plain text and its bytes, its color spans and how many, and its stream
typedef struct
{
    const char *text;
    unsigned long long length;
    const TerminalXtermSpan *span;
    unsigned int spans;
    unsigned int stream;
} JobRunLine;

// the store begun. `woken` wakes the view's thread as a run's thread stores what it reports
void job_runs_begin(const JobRunsWokenCfg *args);
// what the runs' threads stored, taken into the runs and the rows on the view's thread. 1 where the rows changed
int job_runs_step(const JobRunsWokenCfg *args);
// every cell that the store takes released, with the store empty
void job_runs_end(const JobRunsWokenCfg *args);
// what a run reports, pushed from its thread on the ticket ring, with the view's thread woken. The sink of a run that
// the pane starts stores it this way. It holds its type and its run's number. For its start, its job's id. For a line,
// its stream and its text. For its end, its exit code where it has one, and whether it got the stop
void job_runs_reported(const JobRunsReportCfg *args);
// the jobs listed anew from `catalog` where the caller passes it, which then outlives the store's use of it. Else they
// come from the catalog read of the tree at `root`, in the store's own cell. The groups' open flags follow their names.
// The chosen job follows its id, and drops where the catalog no longer lists it
void job_runs_read(const JobRunsRootCfg *args);
// how many rows the pane has
unsigned int job_runs_row_count(const JobRunsRowCfg *args);
// the row `row_at` into `row_out`. 1, or 0 past the last
int job_runs_row_read(const JobRunsRowCfg *args);
// the line of the LINE row `row_at` into `line_out`. 1, or 0 where the row is no line
int job_runs_line_read(const JobRunsRowCfg *args);
// the row `row_at` pressed: a group opened or closed, a job chosen or let go, or a param focused. Also a choice taken,
// a choice of many turned, or a run displayed. 1 where the row takes the keys
int job_runs_row_press(const JobRunsRowCfg *args);
// Every line of the displayed run selected. Then whether they are. A press on a row, or another run displayed, lets
// them go
void job_runs_select_all(void);
int job_runs_selected(void);
// The row `row_at`'s own menu. A job's row has Start, Stop where a run of it goes, Edit and Copy path, each with the
// job's id. A line's row has Copy with the row's number, and Copy all. The rows have the catalog's labels. 1 where the
// row has a menu
int job_runs_menu(const JobRunsRowCfg *args);
// The job with the id `id` chosen, and its newest run displayed. Its file's path relative to the tree goes into
// `path_out`, sized for PATH_MAX_LEN, where the caller passes one. Where `chosen_stays` is 1, the chosen job stays
// as it is. 1, or 0 where the listed catalog has no such job
int job_runs_choose(const JobRunsRowCfg *args);
// `length` bytes of `bytes` typed into the field that has the keys: the filter, or the focused param
void job_runs_type(const JobRunsFieldCfg *args);
// the key `key_name` pressed there. Backspace erases its last character. 1 where the field took it
int job_runs_key(const JobRunsFieldCfg *args);
// the filter, with its bytes into `length_out`
unsigned long long job_runs_filter(const JobRunsFieldCfg *args);
// whether the filter is the field that takes the keys
int job_runs_filter_focused(const JobRunsFieldCfg *args);
// the keys moved to the filter
void job_runs_filter_focus(const JobRunsFieldCfg *args);
// the scroll top that brings the last row into view, for a pane `capacity` rows tall scrolled to `scroll_top`. It is
// that only where the pane was at the last row before the rows last grew. Else it is `scroll_top`
unsigned int job_runs_follow(const JobRunsScrollCfg *args);
// the chosen job started in the tree at `root` with the form's values. 1, or 0 with the refusal in place
int job_runs_start(const JobRunsRunCfg *args);
// the displayed run stopped where it goes on. 1, or 0 where none goes on
int job_runs_stop(const JobRunsRunCfg *args);
// the refusal of the last start, with its bytes into `length_out`, empty where it started
const char *job_runs_refusal(const JobRunsRunCfg *args);
// whether the displayed run goes on
int job_runs_live(const JobRunsRunCfg *args);
// the id of the chosen job, empty where the user chose none
const char *job_runs_chosen(const JobRunsRunCfg *args);

struct JobRunsReportCfg
{
    unsigned int type;
    unsigned long long run;
    const char *job;
    unsigned int stream;
    const char *text;
    int has_code;
    long long code;
    int stopped;
};

struct JobRunsWokenCfg
{
    void (*woken)(void);
};

struct JobRunsRootCfg
{
    const char *root;
    const Catalog *catalog;
};

struct JobRunsRowCfg
{
    unsigned int row_at;
    JobRunRow *row_out;
    JobRunLine *line_out;
    const char *id;
    char *path_out;
    int chosen_stays;
};

struct JobRunsFieldCfg
{
    const char *bytes;
    unsigned long long length;
    const char *key_name;
    unsigned long long *length_out;
    char *text_out;
};

struct JobRunsScrollCfg
{
    unsigned int scroll_top;
    unsigned int capacity;
};

struct JobRunsRunCfg
{
    const char *root;
    unsigned long long *length_out;
};

typedef struct
{
    void (*begin)(const JobRunsWokenCfg *args);
    int (*step)(const JobRunsWokenCfg *args);
    void (*end)(const JobRunsWokenCfg *args);
} JobRunsWokenNs;
EMBED_TABLE_LAYOUT(JobRunsWokenNs, begin, step, end);
EMBED_TABLE_STORAGE JobRunsWokenNs job_runs_woken EMBED_UNUSED = {
    .begin = job_runs_begin,
    .step = job_runs_step,
    .end = job_runs_end,
};

typedef struct
{
    void (*store)(const JobRunsReportCfg *args);
} JobRunsReportNs;
EMBED_TABLE_LAYOUT(JobRunsReportNs, store);
EMBED_TABLE_STORAGE JobRunsReportNs job_runs_report EMBED_UNUSED = {
    .store = job_runs_reported,
};

typedef struct
{
    void (*read)(const JobRunsRootCfg *args);
} JobRunsRootNs;
EMBED_TABLE_LAYOUT(JobRunsRootNs, read);
EMBED_TABLE_STORAGE JobRunsRootNs job_runs_root EMBED_UNUSED = {
    .read = job_runs_read,
};

typedef struct
{
    unsigned int (*rows)(const JobRunsRowCfg *args);
    int (*row)(const JobRunsRowCfg *args);
    int (*line)(const JobRunsRowCfg *args);
    int (*press)(const JobRunsRowCfg *args);
    int (*menu)(const JobRunsRowCfg *args);
    int (*choose)(const JobRunsRowCfg *args);
} JobRunsRowNs;
EMBED_TABLE_LAYOUT(JobRunsRowNs, rows, row, line, press, menu, choose);
EMBED_TABLE_STORAGE JobRunsRowNs job_runs_row EMBED_UNUSED = {
    .rows = job_runs_row_count,
    .row = job_runs_row_read,
    .line = job_runs_line_read,
    .press = job_runs_row_press,
    .menu = job_runs_menu,
    .choose = job_runs_choose,
};

typedef struct
{
    void (*type)(const JobRunsFieldCfg *args);
    int (*key)(const JobRunsFieldCfg *args);
    unsigned long long (*filter)(const JobRunsFieldCfg *args);
    int (*focused)(const JobRunsFieldCfg *args);
    void (*filter_focus)(const JobRunsFieldCfg *args);
} JobRunsFieldNs;
EMBED_TABLE_LAYOUT(JobRunsFieldNs, type, key, filter, focused, filter_focus);
EMBED_TABLE_STORAGE JobRunsFieldNs job_runs_field EMBED_UNUSED = {
    .type = job_runs_type,
    .key = job_runs_key,
    .filter = job_runs_filter,
    .focused = job_runs_filter_focused,
    .filter_focus = job_runs_filter_focus,
};

typedef struct
{
    unsigned int (*follow)(const JobRunsScrollCfg *args);
} JobRunsScrollNs;
EMBED_TABLE_LAYOUT(JobRunsScrollNs, follow);
EMBED_TABLE_STORAGE JobRunsScrollNs job_runs_scroll EMBED_UNUSED = {
    .follow = job_runs_follow,
};

typedef struct
{
    int (*start)(const JobRunsRunCfg *args);
    int (*stop)(const JobRunsRunCfg *args);
    const char *(*refusal)(const JobRunsRunCfg *args);
    int (*live)(const JobRunsRunCfg *args);
    const char *(*chosen)(const JobRunsRunCfg *args);
} JobRunsRunNs;
EMBED_TABLE_LAYOUT(JobRunsRunNs, start, stop, refusal, live, chosen);
EMBED_TABLE_STORAGE JobRunsRunNs job_runs_run EMBED_UNUSED = {
    .start = job_runs_start,
    .stop = job_runs_stop,
    .refusal = job_runs_refusal,
    .live = job_runs_live,
    .chosen = job_runs_chosen,
};

#endif
