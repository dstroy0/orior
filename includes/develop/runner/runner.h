// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner.h: a job started, its output carried line by line, and the job stopped. The file runner.c makes each step's
// command. The file runner_run.c runs a job's steps on a thread of their own, carries the lines and finds the pages.
//
// A job's steps run one after another in the tree's top folder, and the first that exits other than 0 ends the job.
// Every line that either stream writes goes to the run's sink as it comes. Then the end goes, with the exit code and
// the pages that the job wrote. Each line and the end carry the milliseconds since the run started, to the microsecond,
// which the window's time ruler reads. The window's sink takes them into the Run pane, and the command line's prints
// them.
//
// The window detaches its runs. Their steps get no console of their own on Windows, and a process group of their own
// elsewhere, and only Stop ends them. The command line attaches its runs. They share its console, and the key that
// stops it stops them.
#ifndef RUNNER_H
#define RUNNER_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../program/command_line/catalog.h"
#include "../../program/command_line/command_line_base.h"
#include "../../program/command_line/rings.h"
#include "embed_dispatch_layout.h"
#include "memoria_anularis/memoria_anularis.h"
#include "runner_calls.h"

// the variable that a job's step finds the run's number in. Every step that a run starts has it set, and a command that
// would otherwise reach a window open on the tree reads it
#define RUN_VARIABLE "ORIOR_RUN"

// the ring positions its byte stream and its segments only over counts of two's powers
EMBED_STATIC_ASSERT(MMGR_RING_POW2(LINES_TEXT), "the lines' text ring's bytes are a power of two");
EMBED_STATIC_ASSERT(MMGR_RING_POW2(LINES_MAX), "the lines' record ring's segments are a power of two");

// what a run reports as it goes: its start, each line, then its end, in that order
enum
{
    RUN_EVENT_START,
    RUN_EVENT_LINE,
    RUN_EVENT_END
};

// the max pages a run's end names
#define VIEWS_MAX 256u

// a line put after the lines, with the rings set in place where they are not yet. The oldest lines go for the room
void runner_lines_append(const RunnerLinesCfg *args);
typedef struct
{
    RunLines *lines;
} RunLinesCfg;
// the lines emptied
void lines_clear(const RunLinesCfg *args);
// how many lines there are
unsigned int runner_lines_count(const RunnerLinesIndexCfg *args);
// the bytes of the longest line
unsigned long long runner_lines_longest(const RunnerLinesIndexCfg *args);
// the line at `index` copied into `out`, cut to `capacity` with its 0, where the caller gives `out`. The call returns
// its bytes
unsigned long long runner_lines_read(const RunnerLinesIndexCfg *args);

// the runs made attached: they share this process's console, as the command line's do (runner_run.c)
void runs_attach(void);
// a job started, with its steps on a thread of their own, and its number into `run`. 1, or 0 with why
int runner_runs_start(const RunnerErrMsgCfg *args);
// a run waited on until it reports its end
void runner_runs_wait(const RunnerErrMsgRunNumberCfg *args);
// a run, and everything that it started, stopped
int runner_runs_stop(const RunnerErrMsgRunNumberCfg *args);

struct RunnerLinesCfg
{
    RunLines *lines;
    const char *text;
    unsigned long long length;
};

struct RunnerLinesIndexCfg
{
    const RunLines *lines_read;
    unsigned int index;
    char *out;
    unsigned long long capacity;
};

struct RunnerEventCfg
{
    const RunEvent *event;
    VerbaLinea *out;
};

struct RunnerErrMsgRunNumberCfg
{
    VerbaLinea *err_msg;
    unsigned long long run_number;
};

typedef struct
{
    void (*command_set)(const RunnerCommandNameCfg *args);
} RunnerCommandNameNs;
EMBED_TABLE_LAYOUT(RunnerCommandNameNs, command_set);
EMBED_TABLE_STORAGE RunnerCommandNameNs runner_command_name EMBED_UNUSED = {
    .command_set = runner_command_set,
};

typedef struct
{
    int (*command_sets)(const RunnerNameCommandCfg *args);
} RunnerNameCommandNs;
EMBED_TABLE_LAYOUT(RunnerNameCommandNs, command_sets);
EMBED_TABLE_STORAGE RunnerNameCommandNs runner_name_command EMBED_UNUSED = {
    .command_sets = runner_command_sets,
};

typedef struct
{
    void (*command_folder)(const RunnerCommandFolderCfg *args);
} RunnerCommandFolderNs;
EMBED_TABLE_LAYOUT(RunnerCommandFolderNs, command_folder);
EMBED_TABLE_STORAGE RunnerCommandFolderNs runner_runner_command_folder EMBED_UNUSED = {
    .command_folder = runner_command_folder,
};

typedef struct
{
    void (*lines_append)(const RunnerLinesCfg *args);
} RunnerLinesNs;
EMBED_TABLE_LAYOUT(RunnerLinesNs, lines_append);
EMBED_TABLE_STORAGE RunnerLinesNs runner_lines EMBED_UNUSED = {
    .lines_append = runner_lines_append,
};

typedef struct
{
    unsigned int (*lines_count)(const RunnerLinesIndexCfg *args);
    unsigned long long (*lines_longest)(const RunnerLinesIndexCfg *args);
    unsigned long long (*lines_read)(const RunnerLinesIndexCfg *args);
} RunnerLinesIndexNs;
EMBED_TABLE_LAYOUT(RunnerLinesIndexNs, lines_count, lines_longest, lines_read);
EMBED_TABLE_STORAGE RunnerLinesIndexNs runner_lines_index EMBED_UNUSED = {
    .lines_count = runner_lines_count,
    .lines_longest = runner_lines_longest,
    .lines_read = runner_lines_read,
};

typedef struct
{
    int (*system_bash)(const RunnerNameCfg *args);
} RunnerSystemNs;
EMBED_TABLE_LAYOUT(RunnerSystemNs, system_bash);
EMBED_TABLE_STORAGE RunnerSystemNs runner_system EMBED_UNUSED = {
    .system_bash = runner_system_bash,
};

typedef struct
{
    int (*program_words)(const RunnerVariableCfg *args);
} RunnerVariableNs;
EMBED_TABLE_LAYOUT(RunnerVariableNs, program_words);
EMBED_TABLE_STORAGE RunnerVariableNs runner_variable EMBED_UNUSED = {
    .program_words = runner_program_words,
};

typedef struct
{
    int (*shell_words)(const RunnerTextCfg *args);
} RunnerTextNs;
EMBED_TABLE_LAYOUT(RunnerTextNs, shell_words);
EMBED_TABLE_STORAGE RunnerTextNs runner_text EMBED_UNUSED = {
    .shell_words = runner_shell_words,
};

typedef struct
{
    int (*check)(const RunnerErrMsgCfg *args);
    int (*runs_start)(const RunnerErrMsgCfg *args);
} RunnerErrMsgNs;
EMBED_TABLE_LAYOUT(RunnerErrMsgNs, check, runs_start);
EMBED_TABLE_STORAGE RunnerErrMsgNs runner_err_msg EMBED_UNUSED = {
    .check = runner_check,
    .runs_start = runner_runs_start,
};

typedef struct
{
    int (*show)(const RunnerErrMsgRootCfg *args);
} RunnerErrMsgRootNs;
EMBED_TABLE_LAYOUT(RunnerErrMsgRootNs, show);
EMBED_TABLE_STORAGE RunnerErrMsgRootNs runner_err_msg_root EMBED_UNUSED = {
    .show = runner_show,
};

typedef struct
{
    int (*command)(const RunnerCommandCfg *args);
    int (*runs)(const RunnerCommandCfg *args);
} RunnerCommandNs;
EMBED_TABLE_LAYOUT(RunnerCommandNs, command, runs);
EMBED_TABLE_STORAGE RunnerCommandNs runner_command_table EMBED_UNUSED = {
    .command = runner_command,
    .runs = runner_runs,
};

typedef struct
{
    void (*runs_wait)(const RunnerErrMsgRunNumberCfg *args);
    int (*runs_stop)(const RunnerErrMsgRunNumberCfg *args);
} RunnerErrMsgRunNumberNs;
EMBED_TABLE_LAYOUT(RunnerErrMsgRunNumberNs, runs_wait, runs_stop);
EMBED_TABLE_STORAGE RunnerErrMsgRunNumberNs runner_err_msg_run_number EMBED_UNUSED = {
    .runs_wait = runner_runs_wait,
    .runs_stop = runner_runs_stop,
};

#endif
