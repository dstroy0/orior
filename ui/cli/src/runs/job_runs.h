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
// change as the data changes. The file job_runs.c holds the store, the sink and the runs, job_runs_rows.c the sections
// and the rows, and job_runs_form.c the filter and the form.
#ifndef CLI_RUNS_JOB_RUNS_H
#define CLI_RUNS_JOB_RUNS_H
#include "../command_line/catalog.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/terminal/xterm.h"
#include "embed_dispatch_layout.h"

typedef struct CliJobRunsReportCfg CliJobRunsReportCfg;
typedef struct CliJobRunsWokenCfg CliJobRunsWokenCfg;
typedef struct CliJobRunsRootCfg CliJobRunsRootCfg;
typedef struct CliJobRunsRowCfg CliJobRunsRowCfg;
typedef struct CliJobRunsFieldCfg CliJobRunsFieldCfg;
typedef struct CliJobRunsScrollCfg CliJobRunsScrollCfg;
typedef struct CliJobRunsRunCfg CliJobRunsRunCfg;

// the ended runs of a job that the pane keeps. The oldest goes with its lines past them. Also the max bytes that the
// filter or a field takes with its end
#define CLI_JOB_RUNS_RETAINED 10u
#define CLI_JOB_RUNS_FIELD_MAX 4096u

// the rows' types: a group, a job, the chosen job's file and about, a param's field, and a choice of the focused param.
// Also a run of the chosen job, a line of the displayed run, and the end of the displayed run where it ended
#define CLI_JOB_RUN_GROUP 0u
#define CLI_JOB_RUN_JOB 1u
#define CLI_JOB_RUN_ABOUT 2u
#define CLI_JOB_RUN_PARAM 3u
#define CLI_JOB_RUN_CHOICE 4u
#define CLI_JOB_RUN_RUN 5u
#define CLI_JOB_RUN_LINE 6u
#define CLI_JOB_RUN_END 7u

// a row's flags: a group open, and the chosen job or a taken choice. Also a run that goes on, or a job with one that
// goes on. Then a required param, the field that takes the keys, and a param's default that shows for its empty value.
// Last, a run that ended with 0, one that ended otherwise or got the stop, and the displayed run
#define CLI_JOB_RUN_OPEN 0x001u
#define CLI_JOB_RUN_CHOSEN 0x002u
#define CLI_JOB_RUN_LIVE 0x004u
#define CLI_JOB_RUN_REQUIRED 0x008u
#define CLI_JOB_RUN_FOCUSED 0x010u
#define CLI_JOB_RUN_DEFAULTED 0x020u
#define CLI_JOB_RUN_OK 0x040u
#define CLI_JOB_RUN_FAILED 0x080u
#define CLI_JOB_RUN_DISPLAYED 0x100u
// a line of the displayed run while Select all holds every line of it
#define CLI_JOB_RUN_SELECTED 0x200u

// a line's stream: what a step wrote to its output, to its errors, and the command line a step runs
#define CLI_JOB_RUN_STDOUT 0u
#define CLI_JOB_RUN_STDERR 1u
#define CLI_JOB_RUN_COMMAND 2u

// what a run reports, in its order: its start, each line, and its end
#define CLI_JOB_RUNS_STARTED 0u
#define CLI_JOB_RUNS_LINE 1u
#define CLI_JOB_RUNS_ENDED 2u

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
} CliJobRunRow;

// A line of the run displayed: its plain text and its bytes, its color spans and how many, and its stream
typedef struct
{
    const char *text;
    unsigned long long length;
    const CliTerminalXtermSpan *span;
    unsigned int spans;
    unsigned int stream;
} CliJobRunLine;

// the store begun. `woken` wakes the view's thread as a run's thread stores what it reports
void cli_job_runs_begin(const CliJobRunsWokenCfg *args);
// what the runs' threads stored, taken into the runs and the rows on the view's thread. 1 where the rows changed
int cli_job_runs_step(const CliJobRunsWokenCfg *args);
// every cell that the store takes released, with the store empty
void cli_job_runs_end(const CliJobRunsWokenCfg *args);
// what a run reports, pushed from its thread on the ticket ring, with the view's thread woken. The sink of a run that
// the pane starts stores it this way. It holds its type and its run's number. For its start, its job's id. For a line,
// its stream and its text. For its end, its exit code where it has one, and whether it got the stop
void cli_job_runs_reported(const CliJobRunsReportCfg *args);
// the jobs listed anew from `catalog` where the caller passes it, which then outlives the store's use of it. Else they
// come from the catalog read of the tree at `root`, in the store's own cell. The groups' open flags follow their names.
// The chosen job follows its id, and drops where the catalog no longer lists it
void cli_job_runs_read(const CliJobRunsRootCfg *args);
// how many rows the pane has
unsigned int cli_job_runs_row_count(const CliJobRunsRowCfg *args);
// the row `row_at` into `row_out`. 1, or 0 past the last
int cli_job_runs_row_read(const CliJobRunsRowCfg *args);
// the line of the LINE row `row_at` into `line_out`. 1, or 0 where the row is no line
int cli_job_runs_line_read(const CliJobRunsRowCfg *args);
// the row `row_at` pressed: a group opened or closed, a job chosen or let go, or a param focused. Also a choice taken,
// a choice of many turned, or a run displayed. 1 where the row takes the keys
int cli_job_runs_row_press(const CliJobRunsRowCfg *args);
// Every line of the displayed run selected. Then whether they are. A press on a row, or another run displayed, lets
// them go
void cli_job_runs_select_all(void);
int cli_job_runs_selected(void);
// The row `row_at`'s own menu. A job's row has Start, Stop where a run of it goes, Edit and Copy path, each with the
// job's id. A line's row has Copy with the row's number, and Copy all. The rows have the catalog's labels. 1 where the
// row has a menu
int cli_job_runs_menu(const CliJobRunsRowCfg *args);
// The job with the id `id` chosen, and its newest run displayed. Its file's path relative to the tree goes into
// `path_out`, sized for CLI_PATH_MAX_LEN, where the caller passes one. Where `chosen_stays` is 1, the chosen job stays
// as it is. 1, or 0 where the listed catalog has no such job
int cli_job_runs_choose(const CliJobRunsRowCfg *args);
// `length` bytes of `bytes` typed into the field that has the keys: the filter, or the focused param
void cli_job_runs_type(const CliJobRunsFieldCfg *args);
// the key `key_name` pressed there. Backspace erases its last character. 1 where the field took it
int cli_job_runs_key(const CliJobRunsFieldCfg *args);
// the filter, with its bytes into `length_out`
unsigned long long cli_job_runs_filter(const CliJobRunsFieldCfg *args);
// whether the filter is the field that takes the keys
int cli_job_runs_filter_focused(const CliJobRunsFieldCfg *args);
// the keys moved to the filter
void cli_job_runs_filter_focus(const CliJobRunsFieldCfg *args);
// the scroll top that brings the last row into view, for a pane `capacity` rows tall scrolled to `scroll_top`. It is
// that only where the pane was at the last row before the rows last grew. Else it is `scroll_top`
unsigned int cli_job_runs_follow(const CliJobRunsScrollCfg *args);
// the chosen job started in the tree at `root` with the form's values. 1, or 0 with the refusal in place
int cli_job_runs_start(const CliJobRunsRunCfg *args);
// the displayed run stopped where it goes on. 1, or 0 where none goes on
int cli_job_runs_stop(const CliJobRunsRunCfg *args);
// the refusal of the last start, with its bytes into `length_out`, empty where it started
const char *cli_job_runs_refusal(const CliJobRunsRunCfg *args);
// whether the displayed run goes on
int cli_job_runs_live(const CliJobRunsRunCfg *args);
// the id of the chosen job, empty where none is chosen
const char *cli_job_runs_chosen(const CliJobRunsRunCfg *args);

struct CliJobRunsReportCfg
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

struct CliJobRunsWokenCfg
{
    void (*woken)(void);
};

struct CliJobRunsRootCfg
{
    const char *root;
    const CliCatalog *catalog;
};

struct CliJobRunsRowCfg
{
    unsigned int row_at;
    CliJobRunRow *row_out;
    CliJobRunLine *line_out;
    const char *id;
    char *path_out;
    int chosen_stays;
};

struct CliJobRunsFieldCfg
{
    const char *bytes;
    unsigned long long length;
    const char *key_name;
    unsigned long long *length_out;
    char *text_out;
};

struct CliJobRunsScrollCfg
{
    unsigned int scroll_top;
    unsigned int capacity;
};

struct CliJobRunsRunCfg
{
    const char *root;
    unsigned long long *length_out;
};

typedef struct
{
    void (*begin)(const CliJobRunsWokenCfg *args);
    int (*step)(const CliJobRunsWokenCfg *args);
    void (*end)(const CliJobRunsWokenCfg *args);
} CliJobRunsWokenNs;
EMBED_TABLE_LAYOUT(CliJobRunsWokenNs, begin, step, end);
EMBED_TABLE_STORAGE CliJobRunsWokenNs cli_job_runs_woken EMBED_UNUSED = {
    .begin = cli_job_runs_begin,
    .step = cli_job_runs_step,
    .end = cli_job_runs_end,
};

typedef struct
{
    void (*store)(const CliJobRunsReportCfg *args);
} CliJobRunsReportNs;
EMBED_TABLE_LAYOUT(CliJobRunsReportNs, store);
EMBED_TABLE_STORAGE CliJobRunsReportNs cli_job_runs_report EMBED_UNUSED = {
    .store = cli_job_runs_reported,
};

typedef struct
{
    void (*read)(const CliJobRunsRootCfg *args);
} CliJobRunsRootNs;
EMBED_TABLE_LAYOUT(CliJobRunsRootNs, read);
EMBED_TABLE_STORAGE CliJobRunsRootNs cli_job_runs_root EMBED_UNUSED = {
    .read = cli_job_runs_read,
};

typedef struct
{
    unsigned int (*rows)(const CliJobRunsRowCfg *args);
    int (*row)(const CliJobRunsRowCfg *args);
    int (*line)(const CliJobRunsRowCfg *args);
    int (*press)(const CliJobRunsRowCfg *args);
    int (*menu)(const CliJobRunsRowCfg *args);
    int (*choose)(const CliJobRunsRowCfg *args);
} CliJobRunsRowNs;
EMBED_TABLE_LAYOUT(CliJobRunsRowNs, rows, row, line, press, menu, choose);
EMBED_TABLE_STORAGE CliJobRunsRowNs cli_job_runs_row EMBED_UNUSED = {
    .rows = cli_job_runs_row_count,
    .row = cli_job_runs_row_read,
    .line = cli_job_runs_line_read,
    .press = cli_job_runs_row_press,
    .menu = cli_job_runs_menu,
    .choose = cli_job_runs_choose,
};

typedef struct
{
    void (*type)(const CliJobRunsFieldCfg *args);
    int (*key)(const CliJobRunsFieldCfg *args);
    unsigned long long (*filter)(const CliJobRunsFieldCfg *args);
    int (*focused)(const CliJobRunsFieldCfg *args);
    void (*filter_focus)(const CliJobRunsFieldCfg *args);
} CliJobRunsFieldNs;
EMBED_TABLE_LAYOUT(CliJobRunsFieldNs, type, key, filter, focused, filter_focus);
EMBED_TABLE_STORAGE CliJobRunsFieldNs cli_job_runs_field EMBED_UNUSED = {
    .type = cli_job_runs_type,
    .key = cli_job_runs_key,
    .filter = cli_job_runs_filter,
    .focused = cli_job_runs_filter_focused,
    .filter_focus = cli_job_runs_filter_focus,
};

typedef struct
{
    unsigned int (*follow)(const CliJobRunsScrollCfg *args);
} CliJobRunsScrollNs;
EMBED_TABLE_LAYOUT(CliJobRunsScrollNs, follow);
EMBED_TABLE_STORAGE CliJobRunsScrollNs cli_job_runs_scroll EMBED_UNUSED = {
    .follow = cli_job_runs_follow,
};

typedef struct
{
    int (*start)(const CliJobRunsRunCfg *args);
    int (*stop)(const CliJobRunsRunCfg *args);
    const char *(*refusal)(const CliJobRunsRunCfg *args);
    int (*live)(const CliJobRunsRunCfg *args);
    const char *(*chosen)(const CliJobRunsRunCfg *args);
} CliJobRunsRunNs;
EMBED_TABLE_LAYOUT(CliJobRunsRunNs, start, stop, refusal, live, chosen);
EMBED_TABLE_STORAGE CliJobRunsRunNs cli_job_runs_run EMBED_UNUSED = {
    .start = cli_job_runs_start,
    .stop = cli_job_runs_stop,
    .refusal = cli_job_runs_refusal,
    .live = cli_job_runs_live,
    .chosen = cli_job_runs_chosen,
};

#endif
