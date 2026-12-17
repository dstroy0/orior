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
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../command_line/catalog.h"
#include "../command_line/rings.h"
#include "embed_dispatch_layout.h"
#include "memoria_anularis/memoria_anularis.h"
#include "../command_line/cli_internal.h"

typedef struct CliRunnerErrMsgCfg CliRunnerErrMsgCfg;
typedef struct CliRunnerCommandCfg CliRunnerCommandCfg;
typedef struct CliRunnerErrMsgRootCfg CliRunnerErrMsgRootCfg;
typedef struct CliRunnerNameCfg CliRunnerNameCfg;
typedef struct CliRunnerCommandNameCfg CliRunnerCommandNameCfg;
typedef struct CliRunnerLinesCfg CliRunnerLinesCfg;
typedef struct CliRunnerTextCfg CliRunnerTextCfg;
typedef struct CliRunnerCfg CliRunnerCfg;
typedef struct CliRunnerCommandFolderCfg CliRunnerCommandFolderCfg;
typedef struct CliRunnerNameCommandCfg CliRunnerNameCommandCfg;
typedef struct CliRunnerCommandWordCfg CliRunnerCommandWordCfg;
typedef struct CliRunnerLinesIndexCfg CliRunnerLinesIndexCfg;
typedef struct CliRunnerEventCfg CliRunnerEventCfg;
typedef struct CliRunnerVariableCfg CliRunnerVariableCfg;
typedef struct CliRunnerErrMsgRunNumberCfg CliRunnerErrMsgRunNumberCfg;

// the variable that a job's step finds the run's number in. Every step that a run starts has it set, and a command that
// would otherwise reach a window open on the tree reads it
#define CLI_RUN_VARIABLE "ORIOR_RUN"

// the max settings, and the bytes of their texts, a command contains
#define CLI_COMMAND_SETTINGS 64u

#define CLI_COMMAND_TEXT (1u << 16u)

// A command that a step runs: its words, the folder it runs in where it names one, and the settings of its environment.
// Their texts are in its own store
typedef struct
{
    CliWords words;
    char folder[CLI_PATH_MAX_LEN];
    int has_folder;
    PlatformSetting setting[CLI_COMMAND_SETTINGS];
    unsigned int settings;
    char text[CLI_COMMAND_TEXT];
    unsigned int used;
} CliCommand;

// the max runs open at once, and the max lines and bytes of what its steps wrote that a run keeps. Also the bytes that
// one run's rings take in the rings block, its text then its line records, each on the block's boundary. Last, the
// bytes that every run's rings take, the runner's part of the block
#define CLI_RUNS_MAX 16u
#define CLI_LINES_MAX 16384u

#define CLI_LINES_TEXT (1u << 20u)

// A line a run's step wrote: the count of the text bytes put before its first, and its bytes
typedef struct
{
    unsigned int start;
    unsigned int length;
} CliRunnerLine;

// The lines that a run's steps wrote, in MMgr's rings over the run's span of the rings block. The text is a byte ring,
// and the line records are a segment ring with a record a segment. Also the text bytes ever put and ever consumed,
// whose difference places a line's bytes ahead of the text ring's tail. Then whether the rings have their places, and
// the bytes that each ring streams. The oldest lines go as a new one needs the room
typedef struct
{
    mmgr_ring text;
    mmgr_ring line;
    unsigned int text_put;
    unsigned int text_taken;
    int positioned;
    embed_u8 *text_bytes;
    CliRunnerLine *line_bytes;
} CliRunLines;
#define CLI_RUN_LINES_TEXT_AT 0ULL
#define CLI_RUN_LINES_LINE_AT CLI_RINGS_ALIGNED(CLI_LINES_TEXT)
#define CLI_RUN_LINES_SET_BYTES                                                                                        \
    (CLI_RUN_LINES_LINE_AT + CLI_RINGS_ALIGNED((unsigned long long)CLI_LINES_MAX * sizeof(CliRunnerLine)))
#define CLI_RUNNER_LINES_RING_BYTES ((unsigned long long)CLI_RUNS_MAX * CLI_RUN_LINES_SET_BYTES)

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

// What a run reports: its type and number, and for its start, its job. For a line, its stream, "stdout", "stderr" or
// "command", and its text. For its end, its exit code where it has one, and whether it got the stop. Also the pages it
// wrote, by their paths in the tree. Also the program it made, by its path in the tree where it is in the tree. Last,
// the milliseconds since the run started
typedef struct
{
    unsigned int type;
    unsigned long long run;
    const char *job;
    const char *stream;
    const char *text;
    int has_code;
    long long code;
    int stopped;
    const char (*views)[CLI_PATH_MAX_LEN];
    unsigned int view_count;
    const char *made;
    double ms;
} CliRunEvent;

typedef struct
{
    void *context;
    const CliRunEvent *event;
} CliEachEventCfg;

// Where a run's lines and end go
typedef struct
{
    void (*emit)(const CliEachEventCfg *args);
    void *context;
} CliRunSink;

// a command begun with its program; a word put after its words; a setting put; whether it sets `name`; and its folder
// set
void cli_command_begin(const CliRunnerCfg *args);
void cli_command_word(const CliRunnerCommandWordCfg *args);
void cli_command_set(const CliRunnerCommandNameCfg *args);
int cli_command_sets(const CliRunnerNameCommandCfg *args);
void cli_command_folder(const CliRunnerCommandFolderCfg *args);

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

// the bash that runs the tree's scripts, into `path`, sized for CLI_PATH_MAX_LEN. It is ORIOR_BASH, else the one that
// Toolchains names, else bash off Windows and Git's on it. 1, or 0 with why
int cli_runner_bash(const CliRunnerNameCfg *args);
// the Python that runs them: ORIOR_PYTHON, else the one that Toolchains names, else python on Windows and python3
// elsewhere
void cli_runner_python(const CliRunnerNameCfg *args);
// the bash this system offers, where neither ORIOR_BASH nor Toolchains names one: 1, or 0 with why given
// (platform/windows_runner.c, platform/posix_runner.c)
int cli_runner_system_bash(const CliRunnerNameCfg *args);
// a built program under build/ into `path`: 1, or 0 with why given
int cli_runner_build(const CliRunnerNameCfg *args);
// the program and its words that an environment variable names, into `words`. Where its text is a file, as a Windows
// path with its backslashes is, it is one word. Else its words split as a shell splits them. 1, or 0 where it has no
// value or names nothing
int cli_runner_program_words(const CliRunnerVariableCfg *args);
// `text` split into words the way a shell does for plain words, single quotes and double quotes: 1, or 0 with why given
int cli_runner_shell_words(const CliRunnerTextCfg *args);
// why `values` do not suit the job: a value that it needs is not there, or a given value is not among a choice's
// values. 1 where they suit it
int cli_runner_check(const CliRunnerErrMsgCfg *args);
// the line that each step the job runs with these values shows, passed to `each`. 1, or 0 with why
int cli_runner_show(const CliRunnerErrMsgRootCfg *args);
// the command a step runs into `command`, with the line the window shows for it into `displayed`: 1, or 0 with why
// given
int cli_runner_command(const CliRunnerCommandCfg *args);
// whether a step runs with these values. Every param that an Only names must have the value it names. Every param that
// a Given names must have a value
int cli_runner_runs(const CliRunnerCommandCfg *args);

// the runs made attached: they share this process's console, as the command line's do (runner_run.c)
void cli_runs_attach(void);
// a job started, with its steps on a thread of their own, and its number into `run`. 1, or 0 with why
int cli_runs_start(const CliRunnerErrMsgCfg *args);
// a run waited on until it reports its end
void cli_runs_wait(const CliRunnerErrMsgRunNumberCfg *args);
// a run, and everything that it started, stopped
int cli_runs_stop(const CliRunnerErrMsgRunNumberCfg *args);

struct CliRunnerErrMsgCfg
{
    VerbaLinea *err_msg;
    const char *root;
    const CliCatalog *catalog;
    unsigned int job;
    const CliValues *values;
    CliRunSink sink;
    unsigned long long *run_number_pointer;
};

struct CliRunnerCommandCfg
{
    CliCommand *command;
    VerbaLinea *err_msg;
    const char *root;
    const CliCatalog *catalog;
    const CliValues *values;
    const CliStep *step;
    VerbaLinea *displayed;
};

struct CliRunnerErrMsgRootCfg
{
    VerbaLinea *err_msg;
    const char *root;
    const CliCatalog *catalog;
    unsigned int job;
    const CliValues *values;
    void (*each)(const CliEachDisplayedCfg *args);
    void *context;
};

struct CliRunnerNameCfg
{
    const char *name;
    char *path;
    VerbaLinea *err_msg;
    const char *root;
};

struct CliRunnerCommandNameCfg
{
    CliCommand *command;
    const char *name;
    const char *value;
};

struct CliRunnerLinesCfg
{
    CliRunLines *lines;
    const char *text;
    unsigned long long length;
};

struct CliRunnerTextCfg
{
    const char *text;
    VerbaLinea *err_msg;
    CliWords *words;
};

struct CliRunnerCfg
{
    CliCommand *command;
    const char *program;
};

struct CliRunnerCommandFolderCfg
{
    CliCommand *command;
    const char *folder;
};

struct CliRunnerNameCommandCfg
{
    const char *name;
    const CliCommand *command_read;
};

struct CliRunnerCommandWordCfg
{
    CliCommand *command;
    const char *word_text;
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

struct CliRunnerVariableCfg
{
    const char *variable;
    CliWords *words;
};

struct CliRunnerErrMsgRunNumberCfg
{
    VerbaLinea *err_msg;
    unsigned long long run_number;
};

typedef struct
{
    void (*command_begin)(const CliRunnerCfg *args);
} CliRunnerNs;
EMBED_TABLE_LAYOUT(CliRunnerNs, command_begin);
EMBED_TABLE_STORAGE CliRunnerNs cli_runner EMBED_UNUSED = {
    .command_begin = cli_command_begin,
};

typedef struct
{
    void (*command_word)(const CliRunnerCommandWordCfg *args);
} CliRunnerCommandWordNs;
EMBED_TABLE_LAYOUT(CliRunnerCommandWordNs, command_word);
EMBED_TABLE_STORAGE CliRunnerCommandWordNs cli_runner_command_word EMBED_UNUSED = {
    .command_word = cli_command_word,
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
    int (*bash)(const CliRunnerNameCfg *args);
    void (*python)(const CliRunnerNameCfg *args);
    int (*build)(const CliRunnerNameCfg *args);
} CliRunnerNameNs;
EMBED_TABLE_LAYOUT(CliRunnerNameNs, bash, python, build);
EMBED_TABLE_STORAGE CliRunnerNameNs cli_runner_name EMBED_UNUSED = {
    .bash = cli_runner_bash,
    .python = cli_runner_python,
    .build = cli_runner_build,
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
