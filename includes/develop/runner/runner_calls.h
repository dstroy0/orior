// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner_calls.h: the part of runner.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef RUNNER_CALLS_H
#define RUNNER_CALLS_H
#include "../../base/callback_cfg/callback_cfg.h"
#include "../../base/rings/rings_calls.h"
#include "../../base/system_calls/system_calls.h"
#include "../../program/catalog/catalog_calls.h"
#include "embed_dispatch_layout.h"
#include "memoria_anularis/memoria_anularis.h"

typedef struct RunnerErrMsgCfg RunnerErrMsgCfg;
typedef struct RunnerCommandCfg RunnerCommandCfg;
typedef struct RunnerErrMsgRootCfg RunnerErrMsgRootCfg;
typedef struct RunnerNameCfg RunnerNameCfg;
typedef struct RunnerCommandNameCfg RunnerCommandNameCfg;
typedef struct RunnerLinesCfg RunnerLinesCfg;
typedef struct RunnerTextCfg RunnerTextCfg;
typedef struct RunnerCfg RunnerCfg;
typedef struct RunnerCommandFolderCfg RunnerCommandFolderCfg;
typedef struct RunnerNameCommandCfg RunnerNameCommandCfg;
typedef struct RunnerCommandWordCfg RunnerCommandWordCfg;
typedef struct RunnerLinesIndexCfg RunnerLinesIndexCfg;
typedef struct RunnerEventCfg RunnerEventCfg;
typedef struct RunnerVariableCfg RunnerVariableCfg;
typedef struct RunnerErrMsgRunNumberCfg RunnerErrMsgRunNumberCfg;

// the max settings, and the bytes of their texts, a command contains
#define COMMAND_SETTINGS 64u

#define COMMAND_TEXT (1u << 16u)

// A command that a step runs: its words, the folder it runs in where it names one, and the settings of its environment.
// Their texts are in its own store
typedef struct
{
    Words words;
    char folder[PATH_MAX_LEN];
    int has_folder;
    PlatformSetting setting[COMMAND_SETTINGS];
    unsigned int settings;
    char text[COMMAND_TEXT];
    unsigned int used;
} Command;

// the max runs open at once, and the max lines and bytes of what its steps wrote that a run keeps. Also the bytes that
// one run's rings take in the rings block, its text then its line records, each on the block's boundary. Last, the
// bytes that every run's rings take, the runner's part of the block
#define RUNNER_RUNS_MAX 16u
#define LINES_MAX 16384u

#define LINES_TEXT (1u << 20u)

// A line a run's step wrote: the count of the text bytes put before its first, and its bytes
typedef struct
{
    unsigned int start;
    unsigned int length;
} RunnerLine;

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
    RunnerLine *line_bytes;
} RunLines;
#define RUN_LINES_TEXT_AT 0ULL
#define RUN_LINES_LINE_AT RINGS_ALIGNED(LINES_TEXT)
#define RUN_LINES_SET_BYTES                                                                                            \
    (RUN_LINES_LINE_AT + RINGS_ALIGNED((unsigned long long)LINES_MAX * EMBED_SIZEOF(RunnerLine)))
#define RUNNER_LINES_RING_BYTES ((unsigned long long)RUNNER_RUNS_MAX * RUN_LINES_SET_BYTES)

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
    const char (*views)[PATH_MAX_LEN];
    unsigned int view_count;
    const char *made;
    double ms;
} RunEvent;

typedef struct
{
    void *context;
    const RunEvent *event;
} EachEventCfg;

// Where a run's lines and end go
typedef struct
{
    void (*emit)(const EachEventCfg *args);
    void *context;
} RunSink;

// a command begun with its program; a word put after its words; a setting put; whether it sets `name`; and its folder
// set
void runner_command_begin(const RunnerCfg *args);
void runner_command_word(const RunnerCommandWordCfg *args);
void runner_command_set(const RunnerCommandNameCfg *args);
int runner_command_sets(const RunnerNameCommandCfg *args);
void runner_command_folder(const RunnerCommandFolderCfg *args);

// the bash that runs the tree's scripts, into `path`, sized for PATH_MAX_LEN. It is ORIOR_BASH, else the one that
// Toolchains names, else bash off Windows and Git's on it. 1, or 0 with why
int runner_bash(const RunnerNameCfg *args);
// the Python that runs them: ORIOR_PYTHON, else the one that Toolchains names, else python on Windows and python3
// elsewhere
void runner_python(const RunnerNameCfg *args);
// the bash this system offers, where neither ORIOR_BASH nor Toolchains names one: 1, or 0 with why given
// (platform/windows_runner.c, platform/posix_runner.c)
int runner_system_bash(const RunnerNameCfg *args);
// a built program under build/ into `path`: 1, or 0 with why given
int runner_build(const RunnerNameCfg *args);
// the program and its words that an environment variable names, into `words`. Where its text is a file, as a Windows
// path with its backslashes is, it is one word. Else its words split as a shell splits them. 1, or 0 where it has no
// value or names nothing
int runner_program_words(const RunnerVariableCfg *args);
// `text` split into words the way a shell does for plain words, single quotes and double quotes: 1, or 0 with why given
int runner_shell_words(const RunnerTextCfg *args);
// why `values` do not suit the job: a value that it needs is not there, or a given value is not among a choice's
// values. 1 where they suit it
int runner_check(const RunnerErrMsgCfg *args);
// the line that each step the job runs with these values shows, passed to `each`. 1, or 0 with why
int runner_show(const RunnerErrMsgRootCfg *args);
// the command a step runs into `command`, with the line the window shows for it into `displayed`: 1, or 0 with why
// given
int runner_command(const RunnerCommandCfg *args);
// whether a step runs with these values. Every param that an Only names must have the value it names. Every param that
// a Given names must have a value
int runner_runs(const RunnerCommandCfg *args);

struct RunnerErrMsgCfg
{
    VerbaLinea *err_msg;
    const char *root;
    const Catalog *catalog;
    unsigned int job;
    const Values *values;
    RunSink sink;
    unsigned long long *run_number_pointer;
};

struct RunnerCommandCfg
{
    Command *command;
    VerbaLinea *err_msg;
    const char *root;
    const Catalog *catalog;
    const Values *values;
    const CatalogStep *step;
    VerbaLinea *displayed;
};

struct RunnerErrMsgRootCfg
{
    VerbaLinea *err_msg;
    const char *root;
    const Catalog *catalog;
    unsigned int job;
    const Values *values;
    void (*each)(const EachDisplayedCfg *args);
    void *context;
};

struct RunnerNameCfg
{
    const char *name;
    char *path;
    VerbaLinea *err_msg;
    const char *root;
};

struct RunnerCommandNameCfg
{
    Command *command;
    const char *name;
    const char *value;
};

struct RunnerTextCfg
{
    const char *text;
    VerbaLinea *err_msg;
    Words *words;
};

struct RunnerCfg
{
    Command *command;
    const char *program;
};

struct RunnerCommandFolderCfg
{
    Command *command;
    const char *folder;
};

struct RunnerNameCommandCfg
{
    const char *name;
    const Command *command_read;
};

struct RunnerCommandWordCfg
{
    Command *command;
    const char *word_text;
};

struct RunnerVariableCfg
{
    const char *variable;
    Words *words;
};

typedef struct
{
    void (*command_begin)(const RunnerCfg *args);
} RunnerNs;
EMBED_TABLE_LAYOUT(RunnerNs, command_begin);
EMBED_TABLE_STORAGE RunnerNs platform_runner EMBED_UNUSED = {
    .command_begin = runner_command_begin,
};

typedef struct
{
    void (*command_word)(const RunnerCommandWordCfg *args);
} RunnerCommandWordNs;
EMBED_TABLE_LAYOUT(RunnerCommandWordNs, command_word);
EMBED_TABLE_STORAGE RunnerCommandWordNs platform_runner_command_word EMBED_UNUSED = {
    .command_word = runner_command_word,
};

typedef struct
{
    int (*bash)(const RunnerNameCfg *args);
    void (*python)(const RunnerNameCfg *args);
    int (*build)(const RunnerNameCfg *args);
} RunnerNameNs;
EMBED_TABLE_LAYOUT(RunnerNameNs, bash, python, build);
EMBED_TABLE_STORAGE RunnerNameNs runner_name EMBED_UNUSED = {
    .bash = runner_bash,
    .python = runner_python,
    .build = runner_build,
};

#endif
