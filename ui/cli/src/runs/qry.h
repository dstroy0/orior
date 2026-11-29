// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// qry.h: query runs as the window watches them, each a .qry in a folder of runs. The window reads them through the
// run's member and the .qry reader (`qry_member.h`, `qry_read.h`), never a copy of them. The file qry.c reads and
// appends, qry_queue.c queues the backend's records, and qry_listed.c lists a tree's runs for the Runs pane
//
// The window views a run whose writer runs in its shared memory, and reads it alone. It reads its records where the
// writer put them, in the order of the writer's schedule. Each read goes on from the place where the last stopped
//
// A finished run's .qry is its records end to end (qry.h), and the code checks each against its CRC. A read of it goes
// on from the byte where the last stopped. Where a writer still writes a record that is not yet whole, the next read
// reads it
//
// The code reads what a record contains for a panic or a critical record, a conference, and a record of at max 4096
// bytes. It reads at max 65536 bytes of it. Of any other record, it reads its name and its count
#ifndef CLI_QRY_H
#define CLI_QRY_H
#include "../command_line/cli_internal.h"
#include "../command_line/pool.h"
#include "embed_dispatch_layout.h"

typedef struct CliQryPathCfg CliQryPathCfg;
typedef struct CliQryPathNameCfg CliQryPathNameCfg;
typedef struct CliQryPathOutCfg CliQryPathOutCfg;
typedef struct CliQryOutCfg CliQryOutCfg;
typedef struct CliQryDataCfg CliQryDataCfg;
typedef struct CliQryPathFromCfg CliQryPathFromCfg;
typedef struct CliQryOutSizeCfg CliQryOutSizeCfg;
typedef struct CliQryPathRootCfg CliQryPathRootCfg;
typedef struct CliQryOutRootCfg CliQryOutRootCfg;
typedef struct CliQryPathPanickedCfg CliQryPathPanickedCfg;
typedef struct CliQryPathFromEachCfg CliQryPathFromEachCfg;
typedef struct CliQryCfg CliQryCfg;
typedef struct CliRunsPaneCfg CliRunsPaneCfg;

// A record of a run, passed on at its read: the record where it is, and its sequence, its count among the run's records
// from 0
typedef struct
{
    void *context;
    const QryRecord *record;
    unsigned long long sequence;
} CliEachRecordCfg;

// the prefix of a conference's records, its question's identity after it
#define CLI_CONFERENCE "conference_"

// the backend's channels to a run, each with a thread of its own. The primary channel is for the regular traps that a
// party gathers, its traces and the files it passes. The control channel is for what steers a run, and the signal
// channel is for its panics and critical records. A record on one never waits behind the records queued on another
enum
{
    CLI_CHANNEL_PRIMARY,
    CLI_CHANNEL_CONTROL,
    CLI_CHANNEL_SIGNAL,
    CLI_CHANNELS
};

// the bytes of every record of the run at `path` named `name`, joined into `out` in the order that the writer wrote
// them. They come from its shared memory while its writer runs, else from its .qry. 1, or 0 with why given (qry.c)
int cli_qry_joined_bytes(const CliQryPathOutCfg *args);
// the names of the records of the .qry whose bytes are `data`, in the order of their first records, into `names`, sized
// for `capacity` of CLI_NAME_MAX_LEN. Returns their count (qry.c)
unsigned int cli_qry_member_names(const CliQryDataCfg *args);
// each record of `name` in the .qry, joined into `out` (qry.c)
void cli_qry_member_join(const CliQryOutCfg *args);
// the bytes the blobs of `name` in `size` bytes of a .qry join to
unsigned long long cli_qry_member_size(const CliQryOutCfg *args);
// the `size` bytes appended to the run at `path` as a record of `name` at `priority`, with the window a member of that
// run. The call waits until a panic or a critical record is on the disk. 1, or 0 with why given (qry.c)
int cli_qry_append(const CliQryPathCfg *args);
// 1 once the writer of the run at `path` made its shared memory and writes. The call waits up to thirty seconds (qry.c)
int cli_qry_ready(const CliQryPathPanickedCfg *args);
// a request to the writer of the run at `path` to write the rest of the run and stop. The window is a member of the run
// for the request, and of none after. 1, or 0 with why given (qry.c)
int cli_qry_stop(const CliQryPathOutCfg *args);
// the run that the window appends its own work to, into `path`, sized for CLI_PATH_MAX_LEN. That is the run that QRY
// names where the window started inside a run, or the one it last joined. 1, or 0 where none (qry.c)
int cli_qry_join(const CliQryCfg *args);
// the window joined to the run at `path`, or to none where `path` is NULL (qry.c)
void cli_qry_join_window(const CliQryPathPanickedCfg *args);
// the `size` bytes queued for the run at `path` as the record `name` at `priority`, on `channel`. A panic or a critical
// record goes on the signal channel, whatever channel the caller names. A record larger than half a channel's ring goes
// to the run before the call returns (qry_queue.c)
void cli_qry_queue(const CliQryPathNameCfg *args);
// whether the run at `path` is live, and the place of the panic on its line where it is
int cli_qry_existing(const CliQryPathPanickedCfg *args);
// each record of the run at `path` from the place `from`, passed to `each` with `context` and counted on from
// `sequence`. While its writer runs, the records come from its shared memory, and `from` is a place in the writer's
// schedule. Else they come from its .qry, and `from` is a byte of it. The place past the last record goes into `next`.
// The .qry's bytes past the last whole record go into `rest`, 0 while the writer runs. Returns 1 while the writer runs,
// else 0 (qry.c)
int cli_qry_records(const CliQryPathFromEachCfg *args);
// a file that the watch of the tree at `root` saw written, `length` bytes of its path from the top of the tree. Where
// it is a run or a folder's overseer.txt, its folder goes among the folders that the next listing reads. Then the code
// marks the listing stale (qry_listed.c)
void cli_qry_run_write(const CliQryPathRootCfg *args);
// the watch's changes lost. The next listing then walks the tree again for its folders of runs (qry_listed.c)
void cli_qry_runs_lose(const CliQryOutRootCfg *args);

// The Runs pane as the window lists it (qry_listed.c): every query run of the tree, each a .qry in a folder of runs.
// The pane finds a run wherever its script started, and the run is live while its writer runs. The window lists the
// runs at the first step after the tree opens, and when the pane comes into sight. It lists them again when the tree's
// watch sees a run or an overseer's lessons written, or loses changes. It also lists them every CLI_RUNS_LIST_LIVE_MS
// while a run is live. While no run is live, the window asks nothing
//
// The window reads a run opened in the pane whole when it opens. While the run is live and the pane shows, it reads on
// every CLI_RUNS_READ_LIVE_MS from where the last read stopped. It reads the run whole again once it ends. The window
// posts a run's first panic as a failed notice at the moment a listing sees it. The strip's Runs icon shows a mark
// while a run is live, in the error's color while a live run panicked
//
// A conference, the records `conference_` and its question's identity with each space as an underscore, shows each line
// `<expert>: <account>` of each of its records. It shows a line that starts `overseer:` as the overseer's decision.
// Each folder's overseer.txt holds lessons, one `lesson <cause> <carrier or *> <stand-in>` a line. They show under the
// folder's runs the beats while a run is live: the runs listed again, and an opened live run read on
#define CLI_RUNS_LIST_LIVE_MS 1000ULL
#define CLI_RUNS_READ_LIVE_MS 400ULL
// the latest records an opened run lists as rows; its panics and conferences show however many came before
#define CLI_RUNS_DISPLAYED_BLOBS 200u
// the rows: the tree has no run, a folder of runs, and a run. Also a panic's head and a line of its text, and a
// conference's question and a line of its accounts. Also an opened run's count of records, and one of its latest
// records. Also the lessons' head and a lesson
#define CLI_RUNS_ROW_EMPTY 0u
#define CLI_RUNS_ROW_FOLDER 1u
#define CLI_RUNS_ROW_RUN 2u
#define CLI_RUNS_ROW_PANIC 3u
#define CLI_RUNS_ROW_PANIC_LINE 4u
#define CLI_RUNS_ROW_QUESTION 5u
#define CLI_RUNS_ROW_ACCOUNT 6u
#define CLI_RUNS_ROW_COUNT 7u
#define CLI_RUNS_ROW_BLOB 8u
#define CLI_RUNS_ROW_LESSONS 9u
#define CLI_RUNS_ROW_LESSON 10u

// A row of the pane: its type, and a run row's path from the top of the tree. Its texts are a folder row's folder, a
// run's name, a panic line's text, and a question. Also an account's text with the expert in `second`, and a record's
// name. Also a lesson's cause, with its carrier in `second` and its stand-in in `third`. The field `number` is a
// panic's or a record's sequence, or the count row's records. The field `size` is a run's or a record's bytes, or the
// count row's bytes after the .qry's last whole record
//
// Also a record's priority, and whether a run is live with the place plus 1 of its panic, 0 where none. Also whether a
// run row is open, and whether an account is the overseer's decision
typedef struct
{
    unsigned int type;
    const char *path;
    const char *text;
    unsigned long long text_length;
    const char *second;
    unsigned long long second_length;
    const char *third;
    unsigned long long third_length;
    unsigned long long number;
    unsigned long long size;
    unsigned int priority;
    int live;
    unsigned long long panicked;
    int open;
    int ruling;
} CliRunsRow;

// what wakes the window as the watch marks the listing stale, `woken`, from the watch's thread
void cli_runs_pane_begin(const CliRunsPaneCfg *args);
// the runs of the tree at `root` listed now
void cli_runs_pane_relist(const CliRunsPaneCfg *args);
// one step of the window at `now_ms` for the tree at `root`, NULL where none is open, with the pane in sight where
// `displayed`. The code lists the runs where it listed none, where the listing is stale, or where a run is live and
// CLI_RUNS_LIST_LIVE_MS passed. Where the pane shows, it reads on each opened live run where CLI_RUNS_READ_LIVE_MS
// passed. Returns 1 where the rows changed (qry_listed.c)
int cli_runs_pane_step(const CliRunsPaneCfg *args);
// when the next beat falls, 0 where the window waits for none (qry_listed.c)
unsigned long long cli_runs_pane_deadline_ms(const CliRunsPaneCfg *args);
// how many rows there are (qry_listed.c)
unsigned int cli_runs_pane_rows(const CliRunsPaneCfg *args);
// the row `at` into `row`: 1, or 0 past the last (qry_listed.c)
int cli_runs_pane_row(const CliRunsPaneCfg *args);
// the run row `at` opened and read, or closed where it is open, for the tree at `root` (qry_listed.c)
void cli_runs_pane_toggle(const CliRunsPaneCfg *args);
// how many runs are live, into `live_out`, and how many of those panicked, into `panicked_out` (qry_listed.c)
void cli_runs_pane_marks(const CliRunsPaneCfg *args);
struct CliRunsPaneCfg
{
    void (*woken)(void);
    const char *root;
    unsigned long long now_ms;
    int displayed;
    unsigned int at;
    CliRunsRow *row;
    unsigned int *live_out;
    unsigned int *panicked_out;
};
struct CliQryPathCfg
{
    const char *path;
    VerbaLinea *err_msg;
    const char *name;
    unsigned long long size;
    const void *bytes;
    unsigned int priority;
};

struct CliQryPathNameCfg
{
    const char *path;
    const char *name;
    unsigned long long size;
    const void *bytes;
    unsigned int priority;
    unsigned int channel_named;
};

struct CliQryPathOutCfg
{
    const char *path;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const char *name;
};

struct CliQryOutCfg
{
    VerbaLinea *out;
    const char *name;
    const unsigned char *data;
    unsigned long long size;
};

struct CliQryDataCfg
{
    const unsigned char *data;
    unsigned long long size;
    char (*names)[CLI_NAME_MAX_LEN];
    unsigned int capacity;
};

struct CliQryPathFromCfg
{
    const char *path;
    unsigned long long from;
    VerbaLinea *out;
    VerbaLinea *err_msg;
};

struct CliQryOutSizeCfg
{
    VerbaLinea *out;
    unsigned long long size;
    const char *text;
};

struct CliQryPathRootCfg
{
    const char *path;
    const char *root;
    unsigned long long length;
};

struct CliQryOutRootCfg
{
    VerbaLinea *out;
    const char *root;
};

struct CliQryPathPanickedCfg
{
    const char *path;
    unsigned long long *panicked;
};

struct CliQryPathFromEachCfg
{
    const char *path;
    unsigned long long from;
    unsigned long long sequence;
    void (*each)(const CliEachRecordCfg *args);
    void *context;
    unsigned long long *next;
    unsigned long long *rest;
};

struct CliQryCfg
{
    char *path_out;
};

typedef struct
{
    int (*joined_bytes)(const CliQryPathOutCfg *args);
    int (*stop)(const CliQryPathOutCfg *args);
} CliQryPathOutNs;
EMBED_TABLE_LAYOUT(CliQryPathOutNs, joined_bytes, stop);
EMBED_TABLE_STORAGE CliQryPathOutNs cli_qry_path_out EMBED_UNUSED = {
    .joined_bytes = cli_qry_joined_bytes,
    .stop = cli_qry_stop,
};

typedef struct
{
    unsigned int (*member_names)(const CliQryDataCfg *args);
} CliQryDataNs;
EMBED_TABLE_LAYOUT(CliQryDataNs, member_names);
EMBED_TABLE_STORAGE CliQryDataNs cli_qry_data EMBED_UNUSED = {
    .member_names = cli_qry_member_names,
};

typedef struct
{
    void (*member_join)(const CliQryOutCfg *args);
    unsigned long long (*member_size)(const CliQryOutCfg *args);
} CliQryOutNs;
EMBED_TABLE_LAYOUT(CliQryOutNs, member_join, member_size);
EMBED_TABLE_STORAGE CliQryOutNs cli_qry_out EMBED_UNUSED = {
    .member_join = cli_qry_member_join,
    .member_size = cli_qry_member_size,
};

typedef struct
{
    int (*append)(const CliQryPathCfg *args);
} CliQryPathNs;
EMBED_TABLE_LAYOUT(CliQryPathNs, append);
EMBED_TABLE_STORAGE CliQryPathNs cli_qry_path EMBED_UNUSED = {
    .append = cli_qry_append,
};

typedef struct
{
    int (*ready)(const CliQryPathPanickedCfg *args);
    void (*join_window)(const CliQryPathPanickedCfg *args);
    int (*existing)(const CliQryPathPanickedCfg *args);
} CliQryPathPanickedNs;
EMBED_TABLE_LAYOUT(CliQryPathPanickedNs, ready, join_window, existing);
EMBED_TABLE_STORAGE CliQryPathPanickedNs cli_qry_path_panicked EMBED_UNUSED = {
    .ready = cli_qry_ready,
    .join_window = cli_qry_join_window,
    .existing = cli_qry_existing,
};

typedef struct
{
    int (*join)(const CliQryCfg *args);
} CliQryNs;
EMBED_TABLE_LAYOUT(CliQryNs, join);
EMBED_TABLE_STORAGE CliQryNs cli_qry EMBED_UNUSED = {
    .join = cli_qry_join,
};

typedef struct
{
    void (*queue)(const CliQryPathNameCfg *args);
} CliQryPathNameNs;
EMBED_TABLE_LAYOUT(CliQryPathNameNs, queue);
EMBED_TABLE_STORAGE CliQryPathNameNs cli_qry_path_name EMBED_UNUSED = {
    .queue = cli_qry_queue,
};

typedef struct
{
    void (*runs_lose)(const CliQryOutRootCfg *args);
} CliQryOutRootNs;
EMBED_TABLE_LAYOUT(CliQryOutRootNs, runs_lose);
EMBED_TABLE_STORAGE CliQryOutRootNs cli_qry_out_root EMBED_UNUSED = {
    .runs_lose = cli_qry_runs_lose,
};

typedef struct
{
    void (*run_write)(const CliQryPathRootCfg *args);
} CliQryPathRootNs;
EMBED_TABLE_LAYOUT(CliQryPathRootNs, run_write);
EMBED_TABLE_STORAGE CliQryPathRootNs cli_qry_path_root EMBED_UNUSED = {
    .run_write = cli_qry_run_write,
};

typedef struct
{
    int (*records)(const CliQryPathFromEachCfg *args);
} CliQryPathFromEachNs;
EMBED_TABLE_LAYOUT(CliQryPathFromEachNs, records);
EMBED_TABLE_STORAGE CliQryPathFromEachNs cli_qry_path_from_each EMBED_UNUSED = {
    .records = cli_qry_records,
};

typedef struct
{
    void (*begin)(const CliRunsPaneCfg *args);
    void (*relist)(const CliRunsPaneCfg *args);
    int (*step)(const CliRunsPaneCfg *args);
    unsigned long long (*deadline_ms)(const CliRunsPaneCfg *args);
    unsigned int (*rows)(const CliRunsPaneCfg *args);
    int (*row)(const CliRunsPaneCfg *args);
    void (*toggle)(const CliRunsPaneCfg *args);
    void (*marks)(const CliRunsPaneCfg *args);
} CliRunsPaneNs;
EMBED_TABLE_LAYOUT(CliRunsPaneNs, begin, relist, step, deadline_ms, rows, row, toggle, marks);
EMBED_TABLE_STORAGE CliRunsPaneNs cli_runs_pane EMBED_UNUSED = {
    .begin = cli_runs_pane_begin,
    .relist = cli_runs_pane_relist,
    .step = cli_runs_pane_step,
    .deadline_ms = cli_runs_pane_deadline_ms,
    .rows = cli_runs_pane_rows,
    .row = cli_runs_pane_row,
    .toggle = cli_runs_pane_toggle,
    .marks = cli_runs_pane_marks,
};

#endif
