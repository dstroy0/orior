// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner.h: a job started, its output carried line by line, and the job stopped. The file runner.c makes each step's
// command, and runner_run.c runs a job's steps on a thread of their own. The file runner_lines.c carries the lines and
// finds the pages.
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
#include "../../../../includes/runner/runner_calls.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../command_line/catalog.h"
#include "../command_line/rings.h"
#include "embed_dispatch_layout.h"
#include "memoria_anularis/memoria_anularis.h"
#include "../command_line/cli_internal.h"

// the variable that a job's step finds the run's number in. Every step that a run starts has it set, and a command that
// would otherwise reach a window open on the tree reads it
#define CLI_RUN_VARIABLE "ORIOR_RUN"

// the ring positions its byte stream and its segments only over counts of two's powers
EMBED_STATIC_ASSERT(MMGR_RING_POW2(CLI_LINES_TEXT), "the lines' text ring's bytes are a power of two");
EMBED_STATIC_ASSERT(MMGR_RING_POW2(CLI_LINES_MAX), "the lines' record ring's segments are a power of two");

// what a run reports as it goes: its start, each line, then its end, in that order
enum
{
    CLI_RUN_EVENT_START,
    CLI_RUN_EVENT_LINE,
    CLI_RUN_EVENT_END
};

// the max pages a run's end names
#define CLI_VIEWS_MAX 256u

// a line put after the lines, with the rings set in place where they are not yet. The oldest lines go for the room
void cli_lines_append(const CliRunnerLinesCfg *args);
typedef struct
{
    CliRunLines *lines;
} CliRunLinesCfg;
// the lines emptied
void cli_lines_clear(const CliRunLinesCfg *args);
// how many lines there are
unsigned int cli_lines_count(const CliRunnerLinesIndexCfg *args);
// the bytes of the longest line
unsigned long long cli_lines_longest(const CliRunnerLinesIndexCfg *args);
// the line at `index` copied into `out`, cut to `capacity` with its 0, where the caller gives `out`. The call returns
// its bytes
unsigned long long cli_lines_read(const CliRunnerLinesIndexCfg *args);

// the runs made attached: they share this process's console, as the command line's do (runner_run.c)
void cli_runs_attach(void);
// a job started, with its steps on a thread of their own, and its number into `run`. 1, or 0 with why
int cli_runs_start(const CliRunnerErrMsgCfg *args);
// a run waited on until it reports its end
void cli_runs_wait(const CliRunnerErrMsgRunNumberCfg *args);
// a run, and everything that it started, stopped
int cli_runs_stop(const CliRunnerErrMsgRunNumberCfg *args);

struct CliRunnerLinesCfg
{
    CliRunLines *lines;
    const char *text;
    unsigned long long length;
};

struct CliRunnerLinesIndexCfg
{
    const CliRunLines *lines_read;
    unsigned int index;
    char *out;
    unsigned long long capacity;
};

struct CliRunnerEventCfg
{
    const CliRunEvent *event;
    VerbaLinea *out;
};

struct CliRunnerErrMsgRunNumberCfg
{
    VerbaLinea *err_msg;
    unsigned long long run_number;
};

typedef struct
{
    void (*command_set)(const CliRunnerCommandNameCfg *args);
} CliRunnerCommandNameNs;
EMBED_TABLE_LAYOUT(CliRunnerCommandNameNs, command_set);
EMBED_TABLE_STORAGE CliRunnerCommandNameNs cli_runner_command_name EMBED_UNUSED = {
    .command_set = cli_command_set,
};

typedef struct
{
    int (*command_sets)(const CliRunnerNameCommandCfg *args);
} CliRunnerNameCommandNs;
EMBED_TABLE_LAYOUT(CliRunnerNameCommandNs, command_sets);
EMBED_TABLE_STORAGE CliRunnerNameCommandNs cli_runner_name_command EMBED_UNUSED = {
    .command_sets = cli_command_sets,
};

typedef struct
{
    void (*command_folder)(const CliRunnerCommandFolderCfg *args);
} CliRunnerCommandFolderNs;
EMBED_TABLE_LAYOUT(CliRunnerCommandFolderNs, command_folder);
EMBED_TABLE_STORAGE CliRunnerCommandFolderNs cli_runner_command_folder EMBED_UNUSED = {
    .command_folder = cli_command_folder,
};

typedef struct
{
    void (*lines_append)(const CliRunnerLinesCfg *args);
} CliRunnerLinesNs;
EMBED_TABLE_LAYOUT(CliRunnerLinesNs, lines_append);
EMBED_TABLE_STORAGE CliRunnerLinesNs cli_runner_lines EMBED_UNUSED = {
    .lines_append = cli_lines_append,
};

typedef struct
{
    unsigned int (*lines_count)(const CliRunnerLinesIndexCfg *args);
    unsigned long long (*lines_longest)(const CliRunnerLinesIndexCfg *args);
    unsigned long long (*lines_read)(const CliRunnerLinesIndexCfg *args);
} CliRunnerLinesIndexNs;
EMBED_TABLE_LAYOUT(CliRunnerLinesIndexNs, lines_count, lines_longest, lines_read);
EMBED_TABLE_STORAGE CliRunnerLinesIndexNs cli_runner_lines_index EMBED_UNUSED = {
    .lines_count = cli_lines_count,
    .lines_longest = cli_lines_longest,
    .lines_read = cli_lines_read,
};

typedef struct
{
    int (*system_bash)(const CliRunnerNameCfg *args);
} CliRunnerSystemNs;
EMBED_TABLE_LAYOUT(CliRunnerSystemNs, system_bash);
EMBED_TABLE_STORAGE CliRunnerSystemNs cli_runner_system EMBED_UNUSED = {
    .system_bash = cli_runner_system_bash,
};

typedef struct
{
    int (*program_words)(const CliRunnerVariableCfg *args);
} CliRunnerVariableNs;
EMBED_TABLE_LAYOUT(CliRunnerVariableNs, program_words);
EMBED_TABLE_STORAGE CliRunnerVariableNs cli_runner_variable EMBED_UNUSED = {
    .program_words = cli_runner_program_words,
};

typedef struct
{
    int (*shell_words)(const CliRunnerTextCfg *args);
} CliRunnerTextNs;
EMBED_TABLE_LAYOUT(CliRunnerTextNs, shell_words);
EMBED_TABLE_STORAGE CliRunnerTextNs cli_runner_text EMBED_UNUSED = {
    .shell_words = cli_runner_shell_words,
};

typedef struct
{
    int (*check)(const CliRunnerErrMsgCfg *args);
    int (*runs_start)(const CliRunnerErrMsgCfg *args);
} CliRunnerErrMsgNs;
EMBED_TABLE_LAYOUT(CliRunnerErrMsgNs, check, runs_start);
EMBED_TABLE_STORAGE CliRunnerErrMsgNs cli_runner_err_msg EMBED_UNUSED = {
    .check = cli_runner_check,
    .runs_start = cli_runs_start,
};

typedef struct
{
    int (*show)(const CliRunnerErrMsgRootCfg *args);
} CliRunnerErrMsgRootNs;
EMBED_TABLE_LAYOUT(CliRunnerErrMsgRootNs, show);
EMBED_TABLE_STORAGE CliRunnerErrMsgRootNs cli_runner_err_msg_root EMBED_UNUSED = {
    .show = cli_runner_show,
};

typedef struct
{
    int (*command)(const CliRunnerCommandCfg *args);
    int (*runs)(const CliRunnerCommandCfg *args);
} CliRunnerCommandNs;
EMBED_TABLE_LAYOUT(CliRunnerCommandNs, command, runs);
EMBED_TABLE_STORAGE CliRunnerCommandNs cli_runner_command_table EMBED_UNUSED = {
    .command = cli_runner_command,
    .runs = cli_runner_runs,
};

typedef struct
{
    void (*runs_wait)(const CliRunnerErrMsgRunNumberCfg *args);
    int (*runs_stop)(const CliRunnerErrMsgRunNumberCfg *args);
} CliRunnerErrMsgRunNumberNs;
EMBED_TABLE_LAYOUT(CliRunnerErrMsgRunNumberNs, runs_wait, runs_stop);
EMBED_TABLE_STORAGE CliRunnerErrMsgRunNumberNs cli_runner_err_msg_run_number EMBED_UNUSED = {
    .runs_wait = cli_runs_wait,
    .runs_stop = cli_runs_stop,
};

#endif
